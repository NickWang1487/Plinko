#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <imm.h>
#endif

void DisableGameIME()
{
#ifdef _WIN32
    ImmDisableIME(0);
#endif
}