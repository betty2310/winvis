#pragma once

#include <windows.h>

// DLL lifetime: every COM object bumps these so DllCanUnloadNow knows when the
// server may be unloaded.
void DllAddRef();
void DllRelease();

extern HINSTANCE g_hinst;
