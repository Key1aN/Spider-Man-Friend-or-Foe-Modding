#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

namespace fofui {

bool Initialize(HWND window, IDirect3DDevice9* device);
void Shutdown();
void BeforeDeviceReset();
void AfterDeviceReset(HRESULT resetResult);
bool BeginFrame();
void RenderFrame();
bool HandleWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
bool WantsKeyboard();
bool WantsMouse();

}  // namespace fofui
