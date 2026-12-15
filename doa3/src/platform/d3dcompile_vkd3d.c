/*
 * d3dcompile_vkd3d.c - System V ABI D3DCompile & D3DCreateBlob backed directly
 * by libvkd3d-shader (pure C, System V ABI).
 *
 * Why we call libvkd3d-shader directly instead of libvkd3d-utils:
 * libvkd3d-utils compiles D3DCompile / D3DCreateBlob and its ID3DBlob vtable
 * with Win64 ms_abi, whereas DXVK-Native's headers and D3D11/DXGI runtime use
 * System V ABI on Linux. Calling libvkd3d-shader directly keeps every function
 * and COM vtable in the process 100% System V ABI and lets us link
 * libvkd3d-shader.a statically with zero extra runtime .so files.
 */
#ifndef _WIN32

#ifndef COBJMACROS
#define COBJMACROS
#endif
#include <windows.h>
#include <d3dcompiler.h>
#include <vkd3d_shader.h>

#include <stdlib.h>
#include <string.h>

typedef struct Doa3Blob {
    ID3D10Blob iface;
    LONG ref;
    void *data;
    SIZE_T size;
} Doa3Blob;

static HRESULT STDMETHODCALLTYPE blob_QueryInterface(ID3D10Blob *iface, REFIID riid, void **out) {
    if (!out) return E_POINTER;
    if (riid && (memcmp(riid, &IID_IUnknown, sizeof(GUID)) == 0 ||
                 memcmp(riid, &IID_ID3D10Blob, sizeof(GUID)) == 0)) {
        iface->lpVtbl->AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE blob_AddRef(ID3D10Blob *iface) {
    Doa3Blob *b = (Doa3Blob *)iface;
    return (ULONG)InterlockedIncrement(&b->ref);
}

static ULONG STDMETHODCALLTYPE blob_Release(ID3D10Blob *iface) {
    Doa3Blob *b = (Doa3Blob *)iface;
    ULONG r = (ULONG)InterlockedDecrement(&b->ref);
    if (r == 0) {
        free(b->data);
        free(b);
    }
    return r;
}

static LPVOID STDMETHODCALLTYPE blob_GetBufferPointer(ID3D10Blob *iface) {
    Doa3Blob *b = (Doa3Blob *)iface;
    return b->data;
}

static SIZE_T STDMETHODCALLTYPE blob_GetBufferSize(ID3D10Blob *iface) {
    Doa3Blob *b = (Doa3Blob *)iface;
    return b->size;
}

static const ID3D10BlobVtbl s_blob_vtbl = {
    blob_QueryInterface,
    blob_AddRef,
    blob_Release,
    blob_GetBufferPointer,
    blob_GetBufferSize,
};

HRESULT WINAPI D3DCreateBlob(SIZE_T size, ID3DBlob **blob) {
    if (!blob) return E_INVALIDARG;
    *blob = NULL;
    Doa3Blob *b = (Doa3Blob *)calloc(1, sizeof(Doa3Blob));
    if (!b) return E_OUTOFMEMORY;
    b->data = calloc(1, size ? size : 1);
    if (!b->data) {
        free(b);
        return E_OUTOFMEMORY;
    }
    b->iface.lpVtbl = (ID3D10BlobVtbl *)&s_blob_vtbl;
    b->ref = 1;
    b->size = size;
    *blob = &b->iface;
    return S_OK;
}

static HRESULT create_blob_copy(const void *src, SIZE_T size, ID3DBlob **out) {
    ID3DBlob *b = NULL;
    HRESULT hr = D3DCreateBlob(size, &b);
    if (FAILED(hr)) return hr;
    if (size && src) memcpy(ID3D10Blob_GetBufferPointer(b), src, size);
    *out = b;
    return S_OK;
}

HRESULT WINAPI D3DCompile(const void *data, SIZE_T data_size, const char *filename,
                          const D3D_SHADER_MACRO *defines, ID3DInclude *include,
                          const char *entrypoint, const char *target,
                          UINT sflags, UINT eflags,
                          ID3DBlob **shader, ID3DBlob **error_messages) {
    (void)include;
    (void)eflags;
    if (shader) *shader = NULL;
    if (error_messages) *error_messages = NULL;
    if (!data || !data_size || !target || !shader) return E_INVALIDARG;

    struct vkd3d_shader_compile_option options[4];
    unsigned int opt_count = 0;

    if (sflags & D3DCOMPILE_PACK_MATRIX_ROW_MAJOR) {
        options[opt_count].name = VKD3D_SHADER_COMPILE_OPTION_PACK_MATRIX_ORDER;
        options[opt_count].value = VKD3D_SHADER_COMPILE_OPTION_PACK_MATRIX_ROW_MAJOR;
        opt_count++;
    } else if (sflags & D3DCOMPILE_PACK_MATRIX_COLUMN_MAJOR) {
        options[opt_count].name = VKD3D_SHADER_COMPILE_OPTION_PACK_MATRIX_ORDER;
        options[opt_count].value = VKD3D_SHADER_COMPILE_OPTION_PACK_MATRIX_COLUMN_MAJOR;
        opt_count++;
    }

    struct vkd3d_shader_macro stack_macros[32];
    struct vkd3d_shader_macro *macros = NULL;
    unsigned int macro_count = 0;
    if (defines) {
        while (defines[macro_count].Name) macro_count++;
        if (macro_count > 0) {
            macros = (macro_count <= 32)
                ? stack_macros
                : (struct vkd3d_shader_macro *)malloc(macro_count * sizeof(*macros));
            if (!macros) return E_OUTOFMEMORY;
            for (unsigned int i = 0; i < macro_count; ++i) {
                macros[i].name = defines[i].Name;
                macros[i].value = defines[i].Definition;
            }
        }
    }

    struct vkd3d_shader_preprocess_info preprocess_info;
    memset(&preprocess_info, 0, sizeof(preprocess_info));
    preprocess_info.type = VKD3D_SHADER_STRUCTURE_TYPE_PREPROCESS_INFO;
    preprocess_info.macros = macros;
    preprocess_info.macro_count = macro_count;

    struct vkd3d_shader_hlsl_source_info hlsl_info;
    memset(&hlsl_info, 0, sizeof(hlsl_info));
    hlsl_info.type = VKD3D_SHADER_STRUCTURE_TYPE_HLSL_SOURCE_INFO;
    hlsl_info.next = (macro_count > 0) ? &preprocess_info : NULL;
    hlsl_info.entry_point = entrypoint ? entrypoint : "main";
    hlsl_info.profile = target;

    struct vkd3d_shader_compile_info compile_info;
    memset(&compile_info, 0, sizeof(compile_info));
    compile_info.type = VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO;
    compile_info.next = &hlsl_info;
    compile_info.source.code = data;
    compile_info.source.size = data_size;
    compile_info.source_type = VKD3D_SHADER_SOURCE_HLSL;
    compile_info.target_type = VKD3D_SHADER_TARGET_DXBC_TPF;
    compile_info.options = options;
    compile_info.option_count = opt_count;
    compile_info.log_level = VKD3D_SHADER_LOG_WARNING;
    compile_info.source_name = filename;

    struct vkd3d_shader_code out_code;
    memset(&out_code, 0, sizeof(out_code));
    char *messages = NULL;

    int rc = vkd3d_shader_compile(&compile_info, &out_code, &messages);

    if (macros && macros != stack_macros) free(macros);

    if (messages) {
        if (error_messages && messages[0]) {
            create_blob_copy(messages, strlen(messages) + 1, error_messages);
        }
        vkd3d_shader_free_messages(messages);
    }

    if (rc < 0) {
        vkd3d_shader_free_shader_code(&out_code);
        return E_FAIL;
    }

    HRESULT hr = create_blob_copy(out_code.code, out_code.size, shader);
    vkd3d_shader_free_shader_code(&out_code);
    return hr;
}

#endif /* !_WIN32 */
