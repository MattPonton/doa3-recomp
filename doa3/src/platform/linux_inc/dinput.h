#ifndef DOA3_LINUX_DINPUT_H
#define DOA3_LINUX_DINPUT_H
#include <windows.h>
typedef struct DIJOYSTATE2 {
    LONG lX, lY, lZ, lRx, lRy, lRz;
    LONG rglSlider[2];
    DWORD rgdwPOV[4];
    BYTE rgbButtons[128];
} DIJOYSTATE2;
#endif
