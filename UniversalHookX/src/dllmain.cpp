#include <Windows.h>
#include <iostream>
#include <thread>

#include "console/console.hpp"

#include "hooks/hooks.hpp"
#include "utils/utils.hpp"
#include "jni/jni_manager.hpp"

#include "dependencies/minhook/MinHook.h"

DWORD WINAPI OnProcessAttach(LPVOID lpParam);
DWORD WINAPI OnProcessDetach(LPVOID lpParam);

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpReserved) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);

        // WarUniverse uses OpenGL (LibGDX)
        U::SetRenderingBackend(OPENGL);

        HANDLE hHandle = CreateThread(NULL, 0, OnProcessAttach, hinstDLL, 0, NULL);
        if (hHandle != NULL) {
            CloseHandle(hHandle);
        }
    } else if (fdwReason == DLL_PROCESS_DETACH && !lpReserved) {
        OnProcessDetach(NULL);
    }

    return TRUE;
}

DWORD WINAPI OnProcessAttach(LPVOID lpParam) {
    Console::Alloc();

    LOG("Rendering backend: %s\n", U::RenderingBackendToStr());
    if (U::GetRenderingBackend() == NONE) {
        LOG("No rendering backend. Press Enter to unload.\n");
        std::cin.get();

        FreeLibraryAndExitThread(reinterpret_cast<HMODULE>(lpParam), 0);
        return 0;
    }

    MH_Initialize();
    
    H::Init();
    
    // Give the Java client time to initialize.
    Sleep(3000);
    
    if (JNI::Initialize()) {
        LOG("JNI ready\n");
    } else {
        LOG("JNI initialization failed\n");
    }

    return 0;
}

DWORD WINAPI OnProcessDetach(LPVOID lpParam) {
    JNI::Shutdown();
    
    H::Free();
    MH_Uninitialize();

    Console::Free();

    return 0;
}
