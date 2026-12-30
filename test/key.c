#include <windows.h>
#include <stdlib.h>
int main(int c,char **v){ HWND h=FindWindowA("XPPartyMain","XP Party"); return !(h&&PostMessageA(h,WM_HOTKEY,atoi(v[1]),0)); }
