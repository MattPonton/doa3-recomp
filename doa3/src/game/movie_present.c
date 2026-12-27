/**
 * Movie-surface presenter (see NOTES.md, "Opening movie").
 *
 * During Sofdec movie playback the game never calls D3DDevice_Present: on
 * Xbox it CSCs each frame straight into the front-buffer flip pair
 * (0x258C000/0x2A24000) and the display just scans them out. Our host
 * swapchain therefore stays black even though frames decode. This module
 * uploads the CSC'd 32bpp frame into a dynamic D3D11 texture, draws it as a
 * fullscreen triangle into the swapchain backbuffer (720x480 anamorphic ->
 * 640x480 window), and presents.
 *
 * Called from the sub_001762B0 (frame copy) wrapper in recomp_manual.c after
 * each completed movie blit. Clobbering the pgraph pipeline state is fine:
 * the game issues no pushbuffer draws while a movie is playing (draws=0).
 */
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>

#include "../audio/dsound_hle.h"
#include "debug_capture.h"
#include "video_settings.h"
#include "xbe_layout.h"   /* DOA3_XBE_ID_* */

#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

#pragma comment(lib, "d3dcompiler.lib")



extern ID3D11Device        *d3d8_GetD3D11Device(void);
extern ID3D11DeviceContext *d3d8_GetD3D11Context(void);
extern ID3D11RenderTargetView *d3d8_GetDefaultRTV(void);
extern ID3D11Texture2D     *d3d8_GetGuestTexture(void);
extern UINT                 d3d8_GetBackbufferWidth(void);
extern UINT                 d3d8_GetBackbufferHeight(void);
extern void                 d3d8_PresentFrame(void);
extern void                 d3d8_RestoreDefaultTarget(void);

static ID3D11Texture2D          *s_tex;
static ID3D11ShaderResourceView *s_srv;
static ID3D11VertexShader       *s_vs;
static ID3D11PixelShader        *s_ps;
static ID3D11SamplerState       *s_smp;
static int s_w, s_h, s_failed;
static int s_host_stopped;
/* Set once the bundled decoder runs out of frames: the movie file is over.
 * doa3_pump_cri_servers uses it to complete the movie through the game's own
 * PLAYEND path when the guest Sofdec stalls and never publishes one. */
int g_doa3_host_movie_ended = 0;
static plm_video_t *s_host_video;
static unsigned char *s_host_frame;
static unsigned s_host_frames;

/* Decoder thread. The story endings are ~22 Mbit/s and pl_mpeg needs 25-35 ms
 * a frame for them -- a whole 30 fps frame period. Decoding them on the game
 * thread cut the pump to ~7 calls/s and the ending played in 5-frame jumps.
 * The thread decodes ahead into a ring; the game thread only picks the frame
 * the audio clock says is due. The slot behind `head` is the frame on screen
 * and is never written while queued frames exist, so the producer stops at
 * DEC_SLOTS - 1 queued frames. */
enum { DEC_SLOTS = 8, DEC_FRAME_SIZE = 720 * 480 * 4 };
static struct {
    HANDLE             thread;
    SRWLOCK            lock;
    CONDITION_VARIABLE room;
    unsigned char     *slot[DEC_SLOTS];
    unsigned           head, count;  /* queued frames, oldest at head */
    int                eof, quit;
} s_dec;

static DWORD WINAPI movie_decode_thread(LPVOID unused)
{
    (void)unused;
    for (;;) {
        plm_frame_t *frame;
        unsigned char *dst;
        AcquireSRWLockExclusive(&s_dec.lock);
        while (!s_dec.quit && s_dec.count >= DEC_SLOTS - 1)
            SleepConditionVariableSRW(&s_dec.room, &s_dec.lock, INFINITE, 0);
        if (s_dec.quit) { ReleaseSRWLockExclusive(&s_dec.lock); break; }
        dst = s_dec.slot[(s_dec.head + s_dec.count) % DEC_SLOTS];
        ReleaseSRWLockExclusive(&s_dec.lock);

        frame = plm_video_decode(s_host_video);
        if (frame)
            plm_frame_to_bgra(frame, dst, 720 * 4);

        AcquireSRWLockExclusive(&s_dec.lock);
        if (frame) s_dec.count++;
        else       s_dec.eof = 1;
        ReleaseSRWLockExclusive(&s_dec.lock);
        if (!frame) break;
    }
    return 0;
}

static int movie_decoder_start(void)
{
    for (int i = 0; i < DEC_SLOTS; i++)
        if (!s_dec.slot[i] && !(s_dec.slot[i] = (unsigned char *)malloc(DEC_FRAME_SIZE)))
            return 0;
    InitializeSRWLock(&s_dec.lock);
    InitializeConditionVariable(&s_dec.room);
    s_dec.head = s_dec.count = 0;
    s_dec.eof = s_dec.quit = 0;
    s_dec.thread = CreateThread(NULL, 0, movie_decode_thread, NULL, 0, NULL);
    return s_dec.thread != NULL;
}

/* Stop the decoder thread and release the decoder (movie over, skipped, or
 * replaced by the next one). */
static void movie_decoder_stop(void)
{
    if (s_dec.thread) {
        AcquireSRWLockExclusive(&s_dec.lock);
        s_dec.quit = 1;
        ReleaseSRWLockExclusive(&s_dec.lock);
        WakeAllConditionVariable(&s_dec.room);
        WaitForSingleObject(s_dec.thread, INFINITE);
        CloseHandle(s_dec.thread);
        s_dec.thread = NULL;
    }
    if (s_host_video) { plm_video_destroy(s_host_video); s_host_video = NULL; }
}
static int16_t *s_host_audio;
static uint32_t s_host_audio_samples;
static uint32_t s_host_audio_submitted;
static int s_host_audio_active;
static LARGE_INTEGER s_host_start, s_host_frequency;

/* The .sfd the game is starting (file name only, from sub_0009DF60's index)
 * and whether the presenter still has to be re-armed for it. The presenter used to be one-shot and
 * hardcoded to ninja.sfd: after the intro it stayed stopped, and the intro's
 * g_doa3_host_movie_ended made doa3_pump_cri_servers force PLAYEND on the
 * story ending the moment it reached PLAYING -- the ending was skipped and
 * the game went straight back to the title. */
static char s_movie_name[64] = "ninja.sfd";
static int  s_movie_pending;

void doa3_movie_select(const char *guest_path)
{
    const char *name = guest_path, *p;
    for (p = guest_path; *p; p++)
        if (*p == '\\' || *p == '/' || *p == ':') name = p + 1;
    extern void movie_prep_start(const char *name);
    snprintf(s_movie_name, sizeof s_movie_name, "%s", name);
    s_movie_pending = 1;
    g_doa3_host_movie_ended = 0;      /* the previous movie's end is not this one's */
    movie_prep_start(s_movie_name);   /* read + decode in the background now */
}

/* The guest movie handle just entered PLAYING: if a new movie was started
 * since the last one finished, restart the presenter on it. Done here rather
 * than at start time so a movie that never reaches PLAYING cannot leave the
 * presenter owning (blanking) the screen. */
void doa3_movie_arm(void)
{
    if (!s_movie_pending) return;
    s_movie_pending = 0;
    if (!s_host_stopped) return;      /* first movie: presenter is still fresh */
    movie_decoder_stop();
    s_host_frame = NULL;
    /* Fresh voice: a movie that played to its end leaves its voice alive,
     * and audio_movie_start would reuse it with its played count still running
     * from the previous movie -- the video clock started minutes ahead and
     * the next movie raced to catch up. */
    audio_movie_stop();
    free(s_host_audio); s_host_audio = NULL;
    s_host_audio_samples = s_host_audio_submitted = 0;
    s_host_audio_active = 0;
    s_host_frames = 0;
    g_doa3_host_movie_ended = 0;
    s_host_stopped = 0;
}

static const char s_hlsl[] =
    "Texture2D t : register(t0); SamplerState s : register(s0);\n"
    "struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };\n"
    "V vsmain(uint id : SV_VertexID) {\n"
    "  V o; float2 uv = float2((id << 1) & 2, id & 2);\n"
    "  o.p = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1); o.uv = uv; return o;\n"
    "}\n"
    "float4 psmain(V i) : SV_Target { return float4(t.Sample(s, i.uv).rgb, 1); }\n";

static int movie_present_init(ID3D11Device *dev, int w, int h)
{
    ID3DBlob *vsb = NULL, *psb = NULL, *err = NULL;
    if (FAILED(D3DCompile(s_hlsl, sizeof(s_hlsl) - 1, "movie_vs", NULL, NULL,
                          "vsmain", "vs_4_0", 0, 0, &vsb, &err)) ||
        FAILED(D3DCompile(s_hlsl, sizeof(s_hlsl) - 1, "movie_ps", NULL, NULL,
                          "psmain", "ps_4_0", 0, 0, &psb, &err))) {
        fprintf(stderr, "[MVPRES] shader compile failed: %s\n",
                err ? (const char *)ID3D10Blob_GetBufferPointer(err) : "?");
        fflush(stderr);
        return 0;
    }
    if (FAILED(ID3D11Device_CreateVertexShader(dev,
            ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb),
            NULL, &s_vs)) ||
        FAILED(ID3D11Device_CreatePixelShader(dev,
            ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb),
            NULL, &s_ps)))
        return 0;
    ID3D10Blob_Release(vsb);
    ID3D10Blob_Release(psb);

    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = w; td.Height = h;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DYNAMIC;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(ID3D11Device_CreateTexture2D(dev, &td, NULL, &s_tex)))
        return 0;
    if (FAILED(ID3D11Device_CreateShaderResourceView(dev,
            (ID3D11Resource *)s_tex, NULL, &s_srv)))
        return 0;

    D3D11_SAMPLER_DESC sd;
    memset(&sd, 0, sizeof(sd));
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    if (FAILED(ID3D11Device_CreateSamplerState(dev, &sd, &s_smp)))
        return 0;

    s_w = w; s_h = h;
    fprintf(stderr, "[MVPRES] initialized (%dx%d -> window)\n", w, h);
    fflush(stderr);
    return 1;
}

static unsigned s_frames = 0;

static int movie_extract_streams(const char *path, uint8_t **video, size_t *video_size,
                                 uint8_t **audio, size_t *audio_size)
{
    FILE *file = fopen(path, "rb");
    uint8_t *input = NULL, *video_output = NULL, *audio_output = NULL;
    long file_size;
    size_t input_size, read_size, position = 0;
    size_t video_output_size = 0, audio_output_size = 0;

    if (!file || fseek(file, 0, SEEK_END) != 0 ||
        (file_size = ftell(file)) <= 0 || fseek(file, 0, SEEK_SET) != 0)
        goto fail;
    input_size = (size_t)file_size;
    input = (uint8_t *)malloc(input_size);
    video_output = (uint8_t *)malloc(input_size);
    audio_output = (uint8_t *)malloc(input_size);
    if (!input || !video_output || !audio_output)
        goto fail;
    read_size = fread(input, 1, input_size, file);
    fclose(file);
    file = NULL;
    if (read_size != input_size)
        goto fail;

    while (position + 6 <= input_size) {
        size_t packet_end, payload;
        uint8_t stream_id;
        while (position + 3 < input_size &&
               (input[position] != 0 || input[position + 1] != 0 ||
                input[position + 2] != 1))
            position++;
        if (position + 6 > input_size)
            break;
        stream_id = input[position + 3];
        if (stream_id != 0xE0 && stream_id != 0xC0) {
            if (stream_id == 0xBA) {
                if ((input[position + 4] & 0xC0) == 0x40) {
                    if (position + 14 > input_size)
                        goto fail;
                    position += 14u + (input[position + 13] & 7u);
                } else {
                    position += 12;
                }
            } else if (stream_id == 0xB9) {
                position += 4;
            } else {
                packet_end = position + 6u +
                    ((size_t)input[position + 4] << 8) + input[position + 5];
                if (packet_end > input_size || packet_end <= position + 6)
                    goto fail;
                position = packet_end;
            }
            continue;
        }
        packet_end = position + 6u +
            ((size_t)input[position + 4] << 8) + input[position + 5];
        if (packet_end > input_size || packet_end <= position + 6)
            goto fail;
        payload = position + 6;
        while (payload < packet_end && input[payload] == 0xFF)
            payload++;
        if (payload + 1 < packet_end && (input[payload] & 0xC0) == 0x40)
            payload += 2;
        if (payload >= packet_end)
            goto fail;
        if ((input[payload] & 0xF0) == 0x20)
            payload += 5;
        else if ((input[payload] & 0xF0) == 0x30)
            payload += 10;
        else if (input[payload] == 0x0F)
            payload++;
        else if ((input[payload] & 0xC0) == 0x80 && payload + 2 < packet_end)
            payload += 3u + input[payload + 2];
        else
            goto fail;
        if (payload > packet_end)
            goto fail;
        if (stream_id == 0xE0) {
            memcpy(video_output + video_output_size, input + payload, packet_end - payload);
            video_output_size += packet_end - payload;
        } else {
            memcpy(audio_output + audio_output_size, input + payload, packet_end - payload);
            audio_output_size += packet_end - payload;
        }
        position = packet_end;
    }
    free(input);
    if (!video_output_size) {
        free(video_output);
        free(audio_output);
        return 0;
    }
    *video = video_output;
    *video_size = video_output_size;
    *audio = audio_output;
    *audio_size = audio_output_size;
    return 1;

fail:
    if (file)
        fclose(file);
    free(input);
    free(video_output);
    free(audio_output);
    return 0;
}

static uint16_t read_be16(const uint8_t *data)
{
    return ((uint16_t)data[0] << 8) | data[1];
}

static uint32_t read_be32(const uint8_t *data)
{
    return ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
           ((uint32_t)data[2] << 8) | data[3];
}

static int16_t clamp_sample(int sample)
{
    if (sample < -32768) return -32768;
    if (sample > 32767) return 32767;
    return (int16_t)sample;
}

static int movie_decode_adx(const uint8_t *data, size_t size,
                            int16_t **pcm, uint32_t *sample_count)
{
    uint32_t samples, rate, frame_count;
    uint16_t data_offset, highpass;
    uint8_t channels, block_size;
    size_t position;
    int history[2][2] = { 0 };
    int coefficient1, coefficient2;
    double x, y, z;
    int16_t *output;

    if (size < 24 || read_be16(data) != 0x8000 || data[4] != 3 ||
        data[6] != 4 || data[7] != 2)
        return 0;
    data_offset = read_be16(data + 2);
    block_size = data[5];
    channels = data[7];
    rate = read_be32(data + 8);
    samples = read_be32(data + 12);
    highpass = read_be16(data + 16);
    position = (size_t)data_offset + 4;
    frame_count = (samples + 31) / 32;
    if (rate != 48000 || block_size != 18 || position > size ||
        (size - position) / (block_size * channels) < frame_count)
        return 0;

    output = (int16_t *)malloc((size_t)samples * channels * sizeof(int16_t));
    if (!output)
        return 0;
    x = sqrt(2.0) - cos(2.0 * 3.14159265358979323846 * highpass / rate);
    y = sqrt(2.0) - 1.0;
    z = (x - sqrt((x + y) * (x - y))) / y;
    coefficient1 = (int)(z * 2.0 * 4096.0 + 0.5);
    coefficient2 = (int)(-z * z * 4096.0 - 0.5);

    for (uint32_t frame = 0; frame < frame_count; frame++) {
        for (unsigned channel = 0; channel < channels; channel++) {
            const uint8_t *block = data + position +
                ((size_t)frame * channels + channel) * block_size;
            int scale = read_be16(block);
            for (unsigned index = 0; index < 32; index++) {
                int nibble = (index & 1) ? (block[2 + index / 2] & 15) :
                                           (block[2 + index / 2] >> 4);
                int sample;
                uint32_t output_index = frame * 32 + index;
                if (nibble >= 8) nibble -= 16;
                sample = nibble * scale +
                    ((coefficient1 * history[channel][0] +
                      coefficient2 * history[channel][1]) >> 12);
                sample = clamp_sample(sample);
                history[channel][1] = history[channel][0];
                history[channel][0] = sample;
                if (output_index < samples)
                    output[(size_t)output_index * channels + channel] = (int16_t)sample;
            }
        }
    }
    *pcm = output;
    *sample_count = samples;
    return 1;
}

static void movie_queue_audio(void)
{
    while (s_host_audio_active && s_host_audio_submitted < s_host_audio_samples) {
        uint32_t remaining = s_host_audio_samples - s_host_audio_submitted;
        int count = remaining > 2048 ? 2048 : (int)remaining;
        int end = s_host_audio_submitted + count == s_host_audio_samples;
        if (!audio_movie_submit(s_host_audio + (size_t)s_host_audio_submitted * 2,
                              count, end))
            break;
        s_host_audio_submitted += count;
    }
    if (s_host_audio_submitted == s_host_audio_samples) {
        free(s_host_audio);
        s_host_audio = NULL;
    }
}

/* Movie preparation off the game thread. Reading a 150-245 MB ending,
 * demuxing it and decoding its whole ADX track used to happen inside the
 * first movie_host_frame call, on the game thread -- the stall at the start
 * of every story ending. doa3_movie_select starts it the moment the game
 * calls its movie starter; by PLAYING it is done or nearly so. */
static struct {
    HANDLE   thread;
    char     name[64];
    char     asset[MAX_PATH];
    int      ok;
    uint8_t *video;
    size_t   video_size;
    int16_t *pcm;
    uint32_t samples;
    int      pcm_ok;
} s_prep;

static DWORD WINAPI movie_prep_thread(LPVOID unused)
{
    char paths[1][MAX_PATH];
    uint8_t *audio = NULL;
    size_t audio_size = 0;
    (void)unused;
    snprintf(paths[0], MAX_PATH, "HDD\\D\\%s", s_prep.name);
    for (int i = 0; i < 1 && !s_prep.ok; i++) {
        if (GetFileAttributesA(paths[i]) == INVALID_FILE_ATTRIBUTES) continue;
        snprintf(s_prep.asset, MAX_PATH, "%s", paths[i]);
        s_prep.ok = movie_extract_streams(paths[i], &s_prep.video, &s_prep.video_size,
                                          &audio, &audio_size);
    }
    if (s_prep.ok)
        s_prep.pcm_ok = movie_decode_adx(audio, audio_size, &s_prep.pcm, &s_prep.samples);
    free(audio);
    return 0;
}

static void movie_prep_discard(void)
{
    if (s_prep.thread) {
        WaitForSingleObject(s_prep.thread, INFINITE);
        CloseHandle(s_prep.thread);
    }
    free(s_prep.video);
    free(s_prep.pcm);
    memset(&s_prep, 0, sizeof s_prep);
}

void movie_prep_start(const char *name)
{
    movie_prep_discard();
    snprintf(s_prep.name, sizeof s_prep.name, "%s", name);
    s_prep.thread = CreateThread(NULL, 0, movie_prep_thread, NULL, 0, NULL);
    if (!s_prep.thread)
        movie_prep_thread(NULL);          /* no thread: prepare inline */
}

/* Wait for the preparation of `name` to finish; 1 if its streams are ready. */
static int movie_prep_take(const char *name)
{
    if (_stricmp(s_prep.name, name) != 0)
        movie_prep_start(name);
    if (s_prep.thread) {
        WaitForSingleObject(s_prep.thread, INFINITE);
        CloseHandle(s_prep.thread);
        s_prep.thread = NULL;
    }
    return s_prep.ok;
}

static const void *movie_host_frame(void)
{
    enum { WIDTH = 720, HEIGHT = 480 };
    if (s_host_stopped)
        return NULL;
    if (!s_host_video) {
        plm_buffer_t *video_buffer;
        if (!movie_prep_take(s_movie_name)) {
            fprintf(stderr, "[HOSTFMV] %s video stream not found\n", s_movie_name);
            movie_prep_discard();
            s_host_stopped = 1;
            return NULL;
        }
        video_buffer = plm_buffer_create_with_memory(s_prep.video, s_prep.video_size, TRUE);
        s_prep.video = NULL;              /* owned by the buffer now */
        s_host_video = plm_video_create_with_buffer(video_buffer, TRUE);
        if (!s_host_video || !plm_video_has_header(s_host_video) ||
            plm_video_get_width(s_host_video) != WIDTH ||
            plm_video_get_height(s_host_video) != HEIGHT ||
            !movie_decoder_start()) {
            fprintf(stderr, "[HOSTFMV] decoder startup failed\n");
            movie_decoder_stop();
            movie_prep_discard();
            s_host_stopped = 1;
            return NULL;
        }
        /* Let the first frame land before the audio clock starts, as when
         * it was decoded inline here. */
        for (int i = 0; i < 500; i++) {
            int ready;
            AcquireSRWLockShared(&s_dec.lock);
            ready = s_dec.count || s_dec.eof;
            ReleaseSRWLockShared(&s_dec.lock);
            if (ready) break;
            Sleep(1);
        }
        QueryPerformanceFrequency(&s_host_frequency);
        QueryPerformanceCounter(&s_host_start);
        if (s_prep.pcm_ok && audio_movie_start()) {
            s_host_audio = s_prep.pcm;
            s_host_audio_samples = s_prep.samples;
            s_prep.pcm = NULL;            /* owned by the presenter now */
            s_host_audio_active = 1;
            movie_queue_audio();
            fprintf(stderr, "[HOSTFMV] ADX audio started (%u samples, 48 kHz stereo)\n",
                s_host_audio_samples);
        } else {
            fprintf(stderr, "[HOSTFMV] ADX audio unavailable; using video clock\n");
        }
        fprintf(stderr, "[HOSTFMV] embedded presenter streaming %s at %.2f fps\n",
            s_prep.asset, plm_video_get_framerate(s_host_video));
        fflush(stderr);
        movie_prep_discard();
    }
    {
        LARGE_INTEGER now;
        unsigned target;
        movie_queue_audio();
        QueryPerformanceCounter(&now);
        if (s_host_audio_active) {
            uint64_t played = audio_movie_samples_played();
            target = played >= s_host_audio_samples ? UINT_MAX :
                (unsigned)(played * 30 / 48000);
        } else
            target = (unsigned)(((now.QuadPart - s_host_start.QuadPart) * 30) /
                                s_host_frequency.QuadPart);
        {
            int popped = 0, ended;
            AcquireSRWLockExclusive(&s_dec.lock);
            while (s_host_frames <= target && s_dec.count) {
                s_host_frame = s_dec.slot[s_dec.head];
                s_dec.head = (s_dec.head + 1) % DEC_SLOTS;
                s_dec.count--;
                s_host_frames++;
                popped = 1;
            }
            ended = s_host_frames <= target && !s_dec.count && s_dec.eof;
            ReleaseSRWLockExclusive(&s_dec.lock);
            if (popped)
                WakeConditionVariable(&s_dec.room);
            if (ended) {
                fprintf(stderr, "[HOSTFMV] presenter ended at frame %u\n", s_host_frames);
                fflush(stderr);
                movie_decoder_stop();
                s_host_stopped = 1;
                g_doa3_host_movie_ended = 1;
            }
        }
    }
    return s_host_frames ? s_host_frame : NULL;
}

static void movie_upload(ID3D11DeviceContext *ctx, const void *src, int pitch)
{
    D3D11_MAPPED_SUBRESOURCE map;
    { extern void doa3_ptinfo_check(const char *); doa3_ptinfo_check("movie-upload"); }
    if (FAILED(ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)s_tex, 0,
                                       D3D11_MAP_WRITE_DISCARD, 0, &map)))
        return;
    for (int y = 0; y < s_h; y++)
        memcpy((char *)map.pData + (size_t)y * map.RowPitch,
               (const char *)src + (size_t)y * pitch, (size_t)s_w * 4);
    ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)s_tex, 0);
}

/* Redraw the last uploaded movie frame and present. Called from the server
 * pump (~60Hz) so the window keeps showing the movie instead of reverting
 * to black when no new frame arrives (decode is slower than realtime, and
 * after a stall/teardown nothing else presents). */
/* One-shot capture of the presented backbuffer to a 24-bit BMP, so the actual
 * rendered frame can be inspected without screen capture. */
/* Hand the screen back to the game when the movie ends.
 *
 * Nothing here presented after the movie, but nothing cleared either, so the
 * swapchain kept flipping between the buffers still holding the last decoded
 * movie frames -- which looks like the FMV replaying at random in low quality.
 * Blank every buffer once and stop the presenter so the game owns the screen. */
/* True while the host presenter still owns the screen (the intro movie is
 * being played by this module, not by the guest's own draws). Guest geometry
 * submitted in that window must not be composited over the movie. */
void d3d8_BindInvalidate(void);   /* d3d8_internal.h */
static void movie_draw_to_guest(ID3D11DeviceContext *ctx);
static void movie_restore_guest_viewport(ID3D11DeviceContext *ctx);
static DWORD    s_guest_movie_tick;   /* last guest-decoded frame shown (non-3.0) */
static unsigned s_guest_movie_frames;

int doa3_movie_host_owns_screen(void)
{
#if defined(DOA3_XBE_ID_USA)
    return !s_host_stopped;
#else
    /* Other builds show the guest's own decoded frames (see
     * doa3_present_movie_guest) and have no host presenter: owning the screen
     * from boot, as 3.0's presenter does until its movie ends, dropped every
     * guest draw and flip forever -- the black screen. Own it only while
     * movie frames are arriving. */
    /* 100 ms is three missed 30 fps movie frames. It used to be 250 ms,
     * which swallowed the first quarter second of the game's own frames
     * after a skip -- the start of its fade out. */
    return s_guest_movie_tick && GetTickCount() - s_guest_movie_tick < 100;
#endif
}

/* Movie compositing (non-3.0). On the console Sofdec colour-converts each
 * frame into the back buffer and the game's own frame loop then draws its 2D
 * over it before flipping: skipping the attract movie runs a 60-frame fade to
 * black that way while the movie keeps playing. Here the movie frame is drawn
 * into the guest target, the game's draws land on top of it, and the game's
 * own Present shows the result. Without guest presents (none seen in the last
 * 100 ms) the movie presents itself as before. */
static DWORD s_guest_present_tick;
int doa3_movie_drop_guest_draws(void)
{
#if defined(DOA3_XBE_ID_USA)
    return doa3_movie_host_owns_screen();
#else
    return 0;
#endif
}
int doa3_movie_composite_present(void)
{
#if defined(DOA3_XBE_ID_USA)
    return 0;
#else
    if (!s_tex) return 0;
    s_guest_present_tick = GetTickCount();
    return 1;
#endif
}
void doa3_movie_after_guest_present(void)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    if (!ctx || !s_tex) return;
    movie_draw_to_guest(ctx);
    movie_restore_guest_viewport(ctx);
    d3d8_RestoreDefaultTarget();
}

/* Show a frame the guest's Sofdec decoder has just colour-converted (32bpp,
 * from the frame-copy wrapper in recomp_manual.c). No host decoding. */
void doa3_present_movie_guest(const void *src, int w, int h, int pitch)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    if (!dev || !ctx || !src || s_failed)
        return;
    if (!s_tex) {
        if (!movie_present_init(dev, w, h)) {
            s_failed = 1;
            fprintf(stderr, "[MVPRES] init FAILED -- movie present disabled\n");
            fflush(stderr);
            return;
        }
    }
    if (w != s_w || h != s_h)
        return;
    movie_upload(ctx, src, pitch);
    movie_draw_to_guest(ctx);
    /* The game is presenting frames of its own: let its Present show this
     * one, with whatever it draws on top. */
    if (!(s_guest_present_tick && GetTickCount() - s_guest_present_tick < 100))
        d3d8_PresentFrame();
    movie_restore_guest_viewport(ctx);
    d3d8_RestoreDefaultTarget();
    s_guest_movie_tick = GetTickCount();
    if (s_guest_movie_frames++ % 300 == 0) {
        fprintf(stderr, "[MVPRES] guest movie frame %u shown\n", s_guest_movie_frames);
        fflush(stderr);
    }
}

/* The game's movie display option (Options, shown on hardware only when the
 * console is set to widescreen): 0 = 4:3, 1 = 16:9. With 16:9 the console
 * zooms the 4:3 movie until it fills the width of the 16:9 picture, cropping
 * the top and bottom. */
static int movie_wants_16_9(void)
{
#if defined(DOA3_XBE_ID_MULTI)
    extern uint32_t doa3_dbg_read8(uint32_t va);
    return video_get_aspect() != VIDEO_ASPECT_4_3_FULL &&
           doa3_dbg_read8(DOA3_IS_PAL() ? 0x005A058Cu : 0x0059FB4Cu) == 1;
#elif defined(DOA3_XBE_ID_JAPAN)
    extern uint32_t doa3_dbg_read8(uint32_t va);
    return video_get_aspect() != VIDEO_ASPECT_4_3_FULL && doa3_dbg_read8(0x0059FB4Cu) == 1;
#elif defined(DOA3_XBE_ID_EUROPE)
    extern uint32_t doa3_dbg_read8(uint32_t va);
    return video_get_aspect() != VIDEO_ASPECT_4_3_FULL && doa3_dbg_read8(0x005A058Cu) == 1;
#else
    return 0;
#endif
}

/* Draw the uploaded movie frame into the guest frame buffer.
 * - Movie option 4:3 (and always in 4:3 Full Screen): a centred 4:3 area the
 *   height of the target, pillarboxed in the wider targets; it fills the
 *   4:3 targets.
 * - Movie option 16:9: the movie fills the width of the 16:9 picture -- the
 *   whole target at 4:3 Anamorphic (a squeezed 16:9 picture) and 16:9, the
 *   centred 16:9 area at 21:9 and 32:9 -- and is 4/3 of that picture's
 *   height, so the top and bottom eighths are cropped, as on the console.
 * The present path then scales the guest frame into the window. The
 * translator's full-target viewport is put back afterwards. */
static void movie_draw_to_guest(ID3D11DeviceContext *ctx)
{
    ID3D11RenderTargetView *rtv = d3d8_GetDefaultRTV();
    const FLOAT black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    FLOAT gw = (FLOAT)d3d8_GetBackbufferWidth(), gh = (FLOAT)d3d8_GetBackbufferHeight();
    D3D11_VIEWPORT vp;
    if (!rtv || gw <= 0.0f || gh <= 0.0f) return;
    if (movie_wants_16_9()) {
        /* Zoom-cut the 4:3 movie to fill the picture width (full width on 4:3
         * Anamorphic, 16:10 and 16:9; centred 16:9 canvas on 21:9/32:9),
         * keeping exact 4:3 pixel proportions (except Anamorphic 4:3, which is
         * intentionally squeezed) with zero black bars. */
        int anamorphic = video_get_aspect() == VIDEO_ASPECT_4_3_ANAMORPHIC;
        FLOAT pw = anamorphic ? gw : gh * 16.0f / 9.0f;
        if (pw > gw) pw = gw;
        vp.Width = pw;
        vp.Height = anamorphic ? gh * 4.0f / 3.0f : pw * 3.0f / 4.0f;
        vp.TopLeftY = (FLOAT)(int)((gh - vp.Height) * 0.5f);
    } else {
        vp.Height = gh;
        vp.Width = gh * 4.0f / 3.0f;
        if (vp.Width > gw) vp.Width = gw;
        vp.TopLeftY = 0.0f;
    }
    vp.TopLeftX = (FLOAT)(int)((gw - vp.Width) * 0.5f);
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;

    d3d8_BindInvalidate();   /* the next NV2A draw rebinds its shaders, layout and samplers */
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &rtv, NULL);
    ID3D11DeviceContext_ClearRenderTargetView(ctx, rtv, black);
    ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
    ID3D11DeviceContext_IASetInputLayout(ctx, NULL);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx,
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(ctx, s_vs, NULL, 0);
    ID3D11DeviceContext_PSSetShader(ctx, s_ps, NULL, 0);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &s_srv);
    ID3D11DeviceContext_PSSetSamplers(ctx, 0, 1, &s_smp);
    ID3D11DeviceContext_Draw(ctx, 3, 0);
}

static void movie_restore_guest_viewport(ID3D11DeviceContext *ctx)
{
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f;
    vp.Width = (FLOAT)d3d8_GetBackbufferWidth();
    vp.Height = (FLOAT)d3d8_GetBackbufferHeight();
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
}

/* True only while the presenter has actually started showing a movie and
 * has not finished: the game leaving the movie early (START during the
 * intro) must stop it, but the same game path runs before any movie exists
 * and must not pre-stop a presenter that has not begun. */
int doa3_movie_presenter_active(void)
{
    return s_tex != NULL && !s_host_stopped;
}

void doa3_movie_present_finish(void)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    ID3D11RenderTargetView *rtv = d3d8_GetDefaultRTV();
    int i;
    if (s_host_stopped && !s_tex)
        return;
    s_host_stopped = 1;
    movie_decoder_stop();             /* skipped with START: stop decoding */
    if (!ctx || !rtv || !s_tex)
        return;
    /* clear each buffer in the chain, not just the current one */
    for (i = 0; i < 3; i++) {
        const FLOAT black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        ID3D11DeviceContext_ClearRenderTargetView(ctx, rtv, black);
        d3d8_PresentFrame();
    }
    movie_restore_guest_viewport(ctx);
    d3d8_RestoreDefaultTarget();
    fprintf(stderr, "[MVPRES] movie finished -- screen released to the game\n");
    fflush(stderr);
}

int g_doa3_capture_shift = 0;   /* >0: write every (1<<shift)-th pixel (smaller files) */
void doa3_capture_backbuffer(const char *path)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    ID3D11Texture2D *bb = d3d8_GetGuestTexture(), *stg = NULL;
    D3D11_TEXTURE2D_DESC td, sd;
    D3D11_MAPPED_SUBRESOURCE map;
    if (!dev || !ctx || !bb) return;
    ID3D11Texture2D_AddRef(bb);
    ID3D11Texture2D_GetDesc(bb, &td);
    sd = td;
    sd.Usage = D3D11_USAGE_STAGING;
    sd.BindFlags = 0;
    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    sd.MiscFlags = 0;
    if (FAILED(ID3D11Device_CreateTexture2D(dev, &sd, NULL, &stg))) {
        ID3D11Texture2D_Release(bb);
        return;
    }
    ID3D11DeviceContext_CopyResource(ctx, (ID3D11Resource *)stg, (ID3D11Resource *)bb);
    if (SUCCEEDED(ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)stg, 0,
                                          D3D11_MAP_READ, 0, &map))) {
        FILE *f = doa3_diag_fopen(path, "wb");
        if (f) {
            int sh = g_doa3_capture_shift, step = 1 << sh;
            int w = (int)td.Width >> sh, h = (int)td.Height >> sh;
            int stride = (w * 3 + 3) & ~3;
            unsigned char hdr[54];
            unsigned size = 54u + (unsigned)(stride * h);
            memset(hdr, 0, sizeof hdr);
            hdr[0] = 'B'; hdr[1] = 'M';
            memcpy(hdr + 2, &size, 4);
            { unsigned off = 54; memcpy(hdr + 10, &off, 4); }
            { unsigned ih = 40; memcpy(hdr + 14, &ih, 4); }
            memcpy(hdr + 18, &w, 4);
            memcpy(hdr + 22, &h, 4);
            { unsigned short pl = 1, bc = 24;
              memcpy(hdr + 26, &pl, 2); memcpy(hdr + 28, &bc, 2); }
            fwrite(hdr, 1, sizeof hdr, f);
            {
                unsigned char *row = (unsigned char *)calloc(1, (size_t)stride);
                for (int y = h - 1; y >= 0; y--) {
                    const unsigned char *src =
                        (const unsigned char *)map.pData + (size_t)(y * step) * map.RowPitch;
                    /* The swap chain is DXGI_FORMAT_R8G8B8A8_UNORM, i.e.
                     * memory order R,G,B,A -- not BGRA as this loop used to
                     * assume. A 24-bit BMP stores B,G,R, so copying straight
                     * through swapped red and blue and every captured frame
                     * read back the wrong colour (the FMV end card came out
                     * blue in the dumps while the window showed it red). */
                    for (int x = 0; x < w; x++) {      /* RGBA -> BGR */
                        row[x * 3 + 0] = src[x * step * 4 + 2];   /* B <- R */
                        row[x * 3 + 1] = src[x * step * 4 + 1];   /* G */
                        row[x * 3 + 2] = src[x * step * 4 + 0];   /* R <- B */
                    }
                    fwrite(row, 1, (size_t)stride, f);
                }
                free(row);
            }
            fclose(f);
            fprintf(stderr, "[CAPTURE] wrote %s (%dx%d)\n", path, w, h);
            fflush(stderr);
        }
        ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)stg, 0);
    }
    ID3D11Texture2D_Release(stg);
    ID3D11Texture2D_Release(bb);
}

/* The periodic scene snapshots (scene_NNNNN.bmp every 3 s) and, before
 * them, the boot-screen glitch finder that shared this spot were removed in
 * 0.0.125-0.0.126, the movie-end and draw-numbered shots in 0.0.136.
 * Targeted captures (aa_*, the method traces) remain in recomp_manual.c. */

void doa3_movie_repaint(void)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    if (s_host_stopped || !ctx || !s_tex || s_failed || !s_frames)
        return;
    {
        const void *host = movie_host_frame();
        if (s_host_stopped) {
            doa3_movie_present_finish();
            return;
        }
        if (host)
            movie_upload(ctx, host, 720 * 4);
    }

    movie_draw_to_guest(ctx);
    d3d8_PresentFrame();
    movie_restore_guest_viewport(ctx);
    /* Hand the output merger back with the depth buffer attached. The
     * movie binds its own render-target view and no depth-stencil view;
     * leaving that bound means every guest draw afterwards runs with no
     * depth test and no depth writes, so the stage comes out in
     * submission order and whatever is drawn last -- the sky backdrop --
     * covers the temple, the ground and the walls. */
    d3d8_RestoreDefaultTarget();
}

void doa3_present_movie_surface(const void *src, int w, int h, int pitch)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    if (s_host_stopped || !dev || !ctx || !src || s_failed)
        return;
    if (!s_tex) {
        if (!movie_present_init(dev, w, h)) {
            s_failed = 1;
            fprintf(stderr, "[MVPRES] init FAILED — movie present disabled\n");
            fflush(stderr);
            return;
        }
    }
    if (w != s_w || h != s_h)
        return;

    {
        const void *host = movie_host_frame();
        if (s_host_stopped) {
            doa3_movie_present_finish();
            return;
        }
        if (host) {
            src = host;
            pitch = w * 4;
        }
    }
    movie_upload(ctx, src, pitch);

    movie_draw_to_guest(ctx);
    d3d8_PresentFrame();                   /* message pump + vsync present */
    movie_restore_guest_viewport(ctx);
    d3d8_RestoreDefaultTarget();           /* see doa3_present_movie_frame */

    s_frames++;
}

/* ---- rollback.74: guest timing, host pictures ------------------------------
 * The guest's Sofdec keeps playing every movie -- its clock, buffering,
 * audio and frame copies -- but its picture decode is skipped (the MPV
 * macroblock loops, recomp_manual.c, while g_doa3_movie_hybrid). That decode
 * ran on the game thread and cost 25-30 ms a picture on a slower PC, every
 * other frame. Instead pl_mpeg decodes the same .sfd on a thread of its own,
 * streaming the video packets from the file, and the n-th guest frame copy
 * of a movie shows the n-th picture in display order. When the thread falls
 * behind it leaves B pictures undecoded (never references) until it has
 * caught up; the screen keeps the previous picture for those. None of this
 * touches the guest, so the controlled clock stays the same on every PC.
 * DOA3_GUEST_MOVIE_DECODE=1 brings back the guest's own decode. */
#if defined(DOA3_XBE_ID_MULTI)
#define GA_MOVIE_TABLE  (DOA3_IS_PAL() ? 0x2D57D8u : 0x2D4DD8u)
#define GA_MOVIE_PLAYER (DOA3_IS_PAL() ? 0x6F7368u : 0x73C308u)
#elif defined(DOA3_XBE_ID_EUROPE)
#define GA_MOVIE_TABLE  0x2D57D8u   /* movie number -> "d:\\xxx.sfd" */
#define GA_MOVIE_PLAYER 0x6F7368u   /* Sofdec player of the running movie; 0 once torn down */
#else
#define GA_MOVIE_TABLE  0x2D4DD8u   /* movie number -> "d:\\xxx.sfd" */
#define GA_MOVIE_PLAYER 0x73C308u   /* Sofdec player of the running movie; 0 once torn down */
#endif
extern ptrdiff_t g_xbox_mem_offset;
#define HY_MEM32(a) (*(volatile uint32_t *)((uintptr_t)(uint32_t)(a) + g_xbox_mem_offset))
#define HY_MEM8(a)  (*(volatile uint8_t *)((uintptr_t)(uint32_t)(a) + g_xbox_mem_offset))
int g_doa3_movie_hybrid = -1;
enum { HY_SLOTS = 8, HY_DEMUX = 1u << 20 };
typedef struct {
    FILE    *file;
    uint8_t *buf;
    size_t   len, pos;
    int      eof;
} HyDemux;
static struct {
    HANDLE             thread;
    SRWLOCK            lock;
    CONDITION_VARIABLE room, ready;
    unsigned char     *slot[HY_SLOTS];
    unsigned char      skip[HY_SLOTS];
    unsigned           head, count;    /* queued pictures, oldest at head */
    unsigned           pushed, popped; /* pictures handed over / taken */
    volatile LONG      want;           /* picture the game is showing */
    int                eof, quit, failed, seen_player;
    char               path[MAX_PATH];
    double             ms_sum, ms_max;
    unsigned           ms_n, skipped, late;
} s_hy;
static int s_hy_locks;

/* Refill the demux window, keeping the unread bytes. */
static int hy_fill(HyDemux *d)
{
    size_t n;
    if (d->pos) { memmove(d->buf, d->buf + d->pos, d->len - d->pos); d->len -= d->pos; d->pos = 0; }
    if (d->eof || d->len == HY_DEMUX) return 0;
    n = fread(d->buf + d->len, 1, HY_DEMUX - d->len, d->file);
    d->len += n;
    if (!n) d->eof = 1;
    return n != 0;
}
/* pl_mpeg asks for more video: demux packets (as movie_extract_streams) until
 * about 64 KB of elementary stream have been appended, or the file ends. */
static void hy_load(plm_buffer_t *self, void *user)
{
    HyDemux *d = (HyDemux *)user;
    size_t wrote = 0;
    while (wrote < 65536) {
        size_t avail = d->len - d->pos, packet_end, payload;
        const uint8_t *in;
        uint8_t id;
        if (avail < 16 && !hy_fill(d) && d->len - d->pos < 6) break;
        in = d->buf + d->pos; avail = d->len - d->pos;
        if (in[0] != 0 || in[1] != 0 || in[2] != 1) { d->pos++; continue; }
        id = in[3];
        if (id == 0xBA) {
            if (avail < 14 && !hy_fill(d)) break;
            in = d->buf + d->pos;
            d->pos += (in[4] & 0xC0) == 0x40 ? 14u + (in[13] & 7u) : 12u;
            continue;
        }
        if (id == 0xB9) { d->pos += 4; continue; }
        packet_end = 6u + ((size_t)in[4] << 8) + in[5];
        if (packet_end > avail) {
            if (!hy_fill(d)) break;
            continue;
        }
        if (id != 0xE0) { d->pos += packet_end; continue; }
        payload = 6;
        while (payload < packet_end && in[payload] == 0xFF) payload++;
        if (payload + 1 < packet_end && (in[payload] & 0xC0) == 0x40) payload += 2;
        if (payload < packet_end) {
            if ((in[payload] & 0xF0) == 0x20) payload += 5;
            else if ((in[payload] & 0xF0) == 0x30) payload += 10;
            else if (in[payload] == 0x0F) payload++;
            else if ((in[payload] & 0xC0) == 0x80 && payload + 2 < packet_end) payload += 3u + in[payload + 2];
        }
        if (payload < packet_end) {
            plm_buffer_write(self, (uint8_t *)in + payload, packet_end - payload);
            wrote += packet_end - payload;
        }
        d->pos += packet_end;
    }
    if (!wrote && d->eof && d->pos >= d->len) self->has_ended = TRUE;
}

/* rollback.78: pictures are kept as Y / Cb / Cr and converted at the frame
 * copy with the game's own tables. Its conversion (0x19EA30 -> 0x19E410 ->
 * MMX loop 0x1A3480) adds three tables of four int16 lanes -- +0x000 by Y,
 * +0x800 and +0x1000 by the two chroma samples -- shifts right by 6 and
 * saturates to bytes (B, G, R, A). There are two table sets, built once by
 * 0x19E9B0: 0xCA09C0 (straight) and 0xC9F1C0, built after 0x19E4A0 bends
 * the curves (luma at half slope through the mid tones, chroma pulled
 * toward grey). The frame copy picks the second set while the picture's
 * time falls inside one of the movie's ranges -- Team NINJA's storm, for
 * one. Using the live tables gives the game's exact colors and levels. */
#define HY_Y_SIZE  (720u * 480u)
#define HY_C_SIZE  (360u * 240u)
static void hy_store_planes(unsigned char *dst, const plm_frame_t *f)
{
    unsigned y;
    for (y = 0; y < 480; y++) memcpy(dst + y * 720u, f->y.data + y * f->y.width, 720);
    for (y = 0; y < 240; y++) {
        memcpy(dst + HY_Y_SIZE + y * 360u, f->cb.data + y * f->cb.width, 360);
        memcpy(dst + HY_Y_SIZE + HY_C_SIZE + y * 360u, f->cr.data + y * f->cr.width, 360);
    }
}
/* Convert one stored picture into the mapped texture with the guest table
 * set at `table` (0 when the game has not built them: pl_mpeg's own). */
static void hy_convert(const unsigned char *src, uint32_t table, unsigned char *out, unsigned pitch)
{
    static int16_t t[3][256][4];
    const unsigned char *Y = src, *Cb = src + HY_Y_SIZE, *Cr = src + HY_Y_SIZE + HY_C_SIZE;
    const unsigned char *c1 = Cb, *c2 = Cr;
    unsigned char full[256];
    int stretch = video_get_movie_full_range();
    unsigned x, y, i;
    if (table >= 0x10000u && table + 0x1800u < 0x08000000u) {
        memcpy(t, (const void *)((uintptr_t)table + g_xbox_mem_offset), sizeof t);
        /* which chroma table is Cb: it moves blue (lane 0) the most */
        if (abs(t[2][255][0] - t[2][128][0]) > abs(t[1][255][0] - t[1][128][0])) { c1 = Cr; c2 = Cb; }
    } else {
        /* no game tables: BT.601 in video levels, as the straight set */
        for (i = 0; i < 256; i++) {
            double v = (double)i, c = v - 128.0;
            t[0][i][0] = t[0][i][1] = t[0][i][2] = (int16_t)(v * 64.0 + 0.5); t[0][i][3] = 0;
            t[1][i][0] = (int16_t)(c * 1.732 * 64.0); t[1][i][1] = (int16_t)(c * -0.336 * 64.0); t[1][i][2] = 0; t[1][i][3] = 0;
            t[2][i][0] = 0; t[2][i][1] = (int16_t)(c * -0.698 * 64.0); t[2][i][2] = (int16_t)(c * 1.371 * 64.0); t[2][i][3] = 0;
        }
    }
    for (i = 0; i < 256; i++) {
        int v = ((int)i - 16) * 255 / 219;
        full[i] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
    for (y = 0; y < 480; y++) {
        const unsigned char *yr = Y + y * 720u;
        const unsigned char *ar = c1 + (y >> 1) * 360u, *br = c2 + (y >> 1) * 360u;
        unsigned char *o = out + (size_t)y * pitch;
        for (x = 0; x < 720; x++) {
            const int16_t *ty = t[0][yr[x]], *ta = t[1][ar[x >> 1]], *tb = t[2][br[x >> 1]];
            for (i = 0; i < 3; i++) {
                int v = (int16_t)(ty[i] + ta[i] + tb[i]) >> 6;   /* paddw wraps; psraw 6 */
                v = v < 0 ? 0 : v > 255 ? 255 : v;               /* packuswb */
                o[i] = stretch ? full[v] : (unsigned char)v;
            }
            o[3] = 0xFF;
            o += 4;
        }
    }
}

static DWORD WINAPI hy_thread(LPVOID unused)
{
    HyDemux d = { 0 };
    plm_buffer_t *buffer = NULL;
    plm_video_t *video = NULL;
    LARGE_INTEGER f;
    (void)unused;
    QueryPerformanceFrequency(&f);
#ifdef _WIN32
    d.file = fopen(s_hy.path, "rb");
#else
    {
        WCHAR wpath[MAX_PATH];
        MultiByteToWideChar(CP_UTF8, 0, s_hy.path, -1, wpath, MAX_PATH);
        d.file = _wfopen(wpath, L"rb");
    }
#endif
    d.buf = (uint8_t *)malloc(HY_DEMUX);
    if (d.file && d.buf && (buffer = plm_buffer_create_with_capacity(1u << 20)) != NULL) {
        plm_buffer_set_load_callback(buffer, hy_load, &d);
        video = plm_video_create_with_buffer(buffer, TRUE);
        if (!video) plm_buffer_destroy(buffer);
    }
    if (!video || !plm_video_has_header(video) ||
        plm_video_get_width(video) != 720 || plm_video_get_height(video) != 480) {
        AcquireSRWLockExclusive(&s_hy.lock);
        s_hy.failed = s_hy.eof = 1;
        ReleaseSRWLockExclusive(&s_hy.lock);
        WakeAllConditionVariable(&s_hy.ready);
        fprintf(stderr, "[HYBRIDFMV] %s: could not start the decoder\n", s_hy.path);
        fflush(stderr);
        goto done;
    }
    for (;;) {
        plm_frame_t *frame;
        unsigned char *dst;
        LARGE_INTEGER t0, t1;
        AcquireSRWLockExclusive(&s_hy.lock);
        while (!s_hy.quit && s_hy.count >= HY_SLOTS - 1)
            SleepConditionVariableSRW(&s_hy.room, &s_hy.lock, INFINITE, 0);
        if (s_hy.quit) { ReleaseSRWLockExclusive(&s_hy.lock); break; }
        dst = s_hy.slot[(s_hy.head + s_hy.count) % HY_SLOTS];
        /* behind: the game already wants a picture past the next one */
        video->skip_b = !s_hy.count && (unsigned)s_hy.want > s_hy.pushed + 1;
        ReleaseSRWLockExclusive(&s_hy.lock);

        QueryPerformanceCounter(&t0);
        frame = plm_video_decode(video);
        if (frame && !video->skipped)
            hy_store_planes(dst, frame);
        QueryPerformanceCounter(&t1);

        AcquireSRWLockExclusive(&s_hy.lock);
        if (frame) {
            double ms = 1000.0 * (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
            s_hy.skip[(s_hy.head + s_hy.count) % HY_SLOTS] = (unsigned char)video->skipped;
            s_hy.count++; s_hy.pushed++;
            if (video->skipped) s_hy.skipped++;
            else { s_hy.ms_sum += ms; s_hy.ms_n++; if (ms > s_hy.ms_max) s_hy.ms_max = ms; }
        } else
            s_hy.eof = 1;
        ReleaseSRWLockExclusive(&s_hy.lock);
        WakeAllConditionVariable(&s_hy.ready);
        if (!frame) break;
    }
done:
    if (video) plm_video_destroy(video);
    if (d.file) fclose(d.file);
    free(d.buf);
    return 0;
}

static void hy_stop(const char *why)
{
    if (!s_hy.thread) return;
    AcquireSRWLockExclusive(&s_hy.lock);
    s_hy.quit = 1;
    ReleaseSRWLockExclusive(&s_hy.lock);
    WakeAllConditionVariable(&s_hy.room);
    WaitForSingleObject(s_hy.thread, INFINITE);
    CloseHandle(s_hy.thread);
    s_hy.thread = NULL;
    fprintf(stderr, "[HYBRIDFMV] %s %s: %u pictures shown, %u decoded (%.1f ms average, %.1f ms worst), "
            "%u B pictures skipped to catch up, %u frames shown late\n",
            s_hy.path, why, s_hy.popped, s_hy.ms_n, s_hy.ms_n ? s_hy.ms_sum / s_hy.ms_n : 0.0,
            s_hy.ms_max, s_hy.skipped, s_hy.late);
    fflush(stderr);
}

static int hy_enabled(void)
{
    if (g_doa3_movie_hybrid < 0) {
#if defined(DOA3_XBE_ID_JAPAN) || defined(DOA3_XBE_ID_EUROPE)
        const char *v = getenv("DOA3_GUEST_MOVIE_DECODE");
        g_doa3_movie_hybrid = !(v && *v == '1');
#else
        g_doa3_movie_hybrid = 0;   /* the movie table and player addresses are 3.1/3.2's */
#endif
        fprintf(stderr, "[HYBRIDFMV] movie pictures decoded by %s\n",
                g_doa3_movie_hybrid ? "the host (pl_mpeg thread); guest picture decode skipped" : "the game (DOA3_GUEST_MOVIE_DECODE)");
    }
    return g_doa3_movie_hybrid;
}

/* Movie start (0xA47E0): the game is about to open this movie. */
void doa3_movie_hybrid_start(uint32_t index)
{
    uint32_t p;
    char name[64];
    unsigned i;
    if (!hy_enabled()) return;
    hy_stop("replaced");
    if (!s_hy_locks) { InitializeSRWLock(&s_hy.lock); InitializeConditionVariable(&s_hy.room);
                       InitializeConditionVariable(&s_hy.ready); s_hy_locks = 1; }
    for (i = 0; i < HY_SLOTS; i++)
        if (!s_hy.slot[i] && !(s_hy.slot[i] = (unsigned char *)malloc(DEC_FRAME_SIZE))) return;
    p = index < 64 ? HY_MEM32(GA_MOVIE_TABLE + 4u * index) : 0;
    name[0] = 0;
    if (p >= 0x10000u && p < 0x08000000u) {
        unsigned n = 0, start = 0;
        char full[64];
        for (i = 0; i < sizeof full - 1; i++) { full[i] = (char)HY_MEM8(p + i); if (!full[i]) break; }
        full[i] = 0;
        for (i = 0; full[i]; i++) if (full[i] == '\\' || full[i] == '/' || full[i] == ':') start = i + 1;
        for (i = start; full[i] && n < sizeof name - 1; i++) name[n++] = full[i];
        name[n] = 0;
    }
    s_hy.head = s_hy.count = s_hy.pushed = s_hy.popped = 0;
    s_hy.want = 0;
    s_hy.eof = s_hy.quit = s_hy.failed = s_hy.seen_player = 0;
    s_hy.ms_sum = s_hy.ms_max = 0; s_hy.ms_n = s_hy.skipped = s_hy.late = 0;
    snprintf(s_hy.path, sizeof s_hy.path, "HDD\\D\\%s", name[0] ? name : "?");
    if (!name[0]) { s_hy.failed = s_hy.eof = 1; fprintf(stderr, "[HYBRIDFMV] movie %u: no file name\n", index); return; }
    s_hy.thread = CreateThread(NULL, 0, hy_thread, NULL, 0, NULL);
    if (!s_hy.thread) s_hy.failed = s_hy.eof = 1;
    fprintf(stderr, "[HYBRIDFMV] movie %u: decoding %s on a host thread\n", index, s_hy.path);
    fflush(stderr);
}

/* Each frame: stop the thread once the game has torn the movie down. */
void doa3_movie_hybrid_poll(void)
{
    if (!s_hy.thread) return;
    if (HY_MEM32(GA_MOVIE_PLAYER)) s_hy.seen_player = 1;
    else if (s_hy.seen_player) hy_stop("ended");
}

/* The guest's frame copy: show the host's picture for this copy. */
void doa3_present_movie_hybrid(uint32_t table)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    unsigned want;
    if (!dev || !ctx || s_failed) return;
    if (!s_tex) {
        if (!movie_present_init(dev, 720, 480)) {
            s_failed = 1;
            fprintf(stderr, "[MVPRES] init FAILED -- movie present disabled\n");
            fflush(stderr);
            return;
        }
    }
    want = (unsigned)InterlockedIncrement(&s_hy.want);
    if (s_hy_locks) {
        int show = -1, waited = 0;
        AcquireSRWLockExclusive(&s_hy.lock);
        while (s_hy.popped < want) {
            if (!s_hy.count) {
                /* a few ms for a picture that is nearly done; never longer */
                if (s_hy.eof || waited++ >= 2 ||
                    !SleepConditionVariableSRW(&s_hy.ready, &s_hy.lock, 3, 0)) {
                    if (!s_hy.count) break;
                }
                continue;
            }
            {   unsigned at = s_hy.head;
                s_hy.head = (s_hy.head + 1) % HY_SLOTS;
                s_hy.count--; s_hy.popped++;
                if (!s_hy.skip[at]) show = (int)at;
            }
        }
        if (s_hy.popped < want && !s_hy.eof) s_hy.late++;
        /* upload under the lock: once the lock is released the producer may
         * reuse every slot but the one behind head */
        if (show >= 0) {
            D3D11_MAPPED_SUBRESOURCE map;
            if (SUCCEEDED(ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)s_tex, 0,
                                                  D3D11_MAP_WRITE_DISCARD, 0, &map))) {
                hy_convert(s_hy.slot[show], table, (unsigned char *)map.pData, map.RowPitch);
                ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)s_tex, 0);
            }
        }
        ReleaseSRWLockExclusive(&s_hy.lock);
        WakeConditionVariable(&s_hy.room);
    }
    movie_draw_to_guest(ctx);
    if (!(s_guest_present_tick && GetTickCount() - s_guest_present_tick < 100))
        d3d8_PresentFrame();
    movie_restore_guest_viewport(ctx);
    d3d8_RestoreDefaultTarget();
    s_guest_movie_tick = GetTickCount();
    if (s_guest_movie_frames++ % 300 == 0) {
        fprintf(stderr, "[HYBRIDFMV] frame copy %u: %u decoded (%.1f ms average), %u B skipped, %u late\n",
                want, s_hy.ms_n, s_hy.ms_n ? s_hy.ms_sum / s_hy.ms_n : 0.0, s_hy.skipped, s_hy.late);
        fflush(stderr);
    }
}
