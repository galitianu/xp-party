#include <windows.h>
#include <stdlib.h>
int main(int c,char **v){ DEVMODEA d; ZeroMemory(&d,sizeof d); d.dmSize=sizeof d; d.dmPelsWidth=atoi(v[1]); d.dmPelsHeight=atoi(v[2]); d.dmFields=DM_PELSWIDTH|DM_PELSHEIGHT; return ChangeDisplaySettingsExA(NULL,&d,NULL,CDS_GLOBAL|CDS_UPDATEREGISTRY,NULL); }
