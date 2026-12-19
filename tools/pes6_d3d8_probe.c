/* A small Win32 x86 guest for testing the D3D8 presentation path. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d8.h>
#include <stdio.h>

static int report_result(const char *operation, HRESULT result)
{
    printf("%s: 0x%08lx\n", operation, (unsigned long)(DWORD)result);
    fflush(stdout);
    return SUCCEEDED(result);
}

static void report_module(const char *name)
{
    char path[MAX_PATH];
    HMODULE module = GetModuleHandleA(name);
    DWORD length = module ? GetModuleFileNameA(module, path, sizeof(path)) : 0;
    if (length && length < sizeof(path)) printf("%s loaded from %s\n", name, path);
    else printf("%s path unavailable\n", name);
}

static int present_frame(IDirect3DDevice8 *device, D3DCOLOR color)
{
    return report_result("Clear", IDirect3DDevice8_Clear(device, 0, NULL, D3DCLEAR_TARGET, color, 1, 0)) &&
           report_result("Present", IDirect3DDevice8_Present(device, NULL, NULL, NULL, NULL));
}

int main(void)
{
    const char *class_name = "PES6-FEX D3D8 probe";
    HINSTANCE instance = GetModuleHandleA(NULL);
    WNDCLASSA window_class = {0};
    window_class.lpfnWndProc = DefWindowProcA;
    window_class.hInstance = instance;
    window_class.lpszClassName = class_name;
    if (!RegisterClassA(&window_class)) {
        fprintf(stderr, "RegisterClassA: %lu\n", (unsigned long)GetLastError());
        return 1;
    }

    HWND window = CreateWindowExA(0, class_name, class_name, WS_OVERLAPPEDWINDOW,
                                  CW_USEDEFAULT, CW_USEDEFAULT, 640, 480, NULL, NULL, instance, NULL);
    IDirect3D8 *d3d = NULL;
    IDirect3DDevice8 *device = NULL;
    int result = 1;
    if (!window) {
        fprintf(stderr, "CreateWindowExA: %lu\n", (unsigned long)GetLastError());
        goto done;
    }

    d3d = Direct3DCreate8(D3D_SDK_VERSION);
    printf("Direct3DCreate8: %s\n", d3d ? "OK" : "failed");
    report_module("d3d8.dll");
    if (!d3d) goto done;

    D3DADAPTER_IDENTIFIER8 adapter = {0};
    if (!report_result("GetAdapterIdentifier", IDirect3D8_GetAdapterIdentifier(d3d, D3DADAPTER_DEFAULT, 0, &adapter)))
        goto done;
    printf("Adapter: %s\n", adapter.Description);
    D3DDISPLAYMODE mode = {0};
    if (!report_result("GetAdapterDisplayMode", IDirect3D8_GetAdapterDisplayMode(d3d, D3DADAPTER_DEFAULT, &mode)))
        goto done;

    D3DPRESENT_PARAMETERS params = {0};
    params.Windowed = TRUE;
    params.SwapEffect = D3DSWAPEFFECT_DISCARD;
    params.BackBufferWidth = 640;
    params.BackBufferHeight = 480;
    params.BackBufferFormat = mode.Format;
    params.hDeviceWindow = window;
    if (!report_result("CreateDevice", IDirect3D8_CreateDevice(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL,
                         window, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &device)))
        goto done;
    if (!present_frame(device, D3DCOLOR_XRGB(0, 64, 128))) goto done;
    params.BackBufferWidth = 800;
    params.BackBufferHeight = 600;
    if (!report_result("Reset", IDirect3DDevice8_Reset(device, &params))) goto done;
    if (!present_frame(device, D3DCOLOR_XRGB(0, 128, 64))) goto done;
    report_module("d3d9.dll");
    report_module("wined3d.dll");
    result = 0;

done:
    if (device) IDirect3DDevice8_Release(device);
    if (d3d) IDirect3D8_Release(d3d);
    if (window) DestroyWindow(window);
    UnregisterClassA(class_name, instance);
    return result;
}
