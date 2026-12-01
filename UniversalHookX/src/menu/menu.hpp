#pragma once

#include <Windows.h>

namespace Menu {
    void InitializeContext(HWND hwnd);
    void Render( );
    int GetSelectedHotkey( );

    inline bool bShowMenu = true;
} // namespace Menu
