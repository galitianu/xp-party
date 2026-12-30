/* How long does Windows sit on the capture card's sound? Records it through the old
 * waveIn interface and through WASAPI at once and lines the two up. */
#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <mmsystem.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
static double now(void){ static LARGE_INTEGER f; LARGE_INTEGER t; if(!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart/f.QuadPart; }
#define MS 12000
static float wa[MS],wb_[MS]; static double T0;
/* loudness per ms, filed under the moment it reached us */
static void put(float *e,double t,const float *x,int n,double rate){ int i; for(i=0;i<n;i++){ int m=(int)((t-T0-(n-1-i)/rate)*1000); if(m>=0&&m<MS) e[m]+=fabsf(x[i]); } }
static double lag(float *a,float *b){ static double p[MS],q[MS]; int i,L,best=0; double bv=-1e99; for(i=1;i<MS;i++){ p[i]=a[i]-a[i-1]>0?a[i]-a[i-1]:0; q[i]=b[i]-b[i-1]>0?b[i]-b[i-1]:0; } for(L=-1500;L<=1500;L++){ double s=0; for(i=2500;i<MS-2500;i++) s+=p[i]*q[i+L]; if(s>bv){ bv=s; best=L; } } return best; }
int main(void){ IMMDeviceEnumerator *en; IMMDeviceCollection *col; IMMDevice *d=NULL; UINT n,i; IAudioClient *ac; IAudioCaptureClient *cc; WAVEFORMATEX *wf; REFERENCE_TIME dp,mp; UINT32 bf; HANDLE ev=CreateEvent(NULL,0,0,NULL); double tsum=0,tmax=0; int tn=0,k; HWAVEIN w; static WAVEHDR h[32]; static short b[32][480*2]; int wn=0; HRESULT r;
  setvbuf(stdout,NULL,_IONBF,0); timeBeginPeriod(1); CoInitializeEx(NULL,COINIT_MULTITHREADED); CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_ALL,&IID_IMMDeviceEnumerator,(void**)&en); IMMDeviceEnumerator_EnumAudioEndpoints(en,eCapture,DEVICE_STATE_ACTIVE,&col); IMMDeviceCollection_GetCount(col,&n);
  for(i=0;i<n&&!d;i++){ IMMDevice *x; IPropertyStore *ps; PROPVARIANT v; IMMDeviceCollection_Item(col,i,&x); IMMDevice_OpenPropertyStore(x,STGM_READ,&ps); PropVariantInit(&v); IPropertyStore_GetValue(ps,&PKEY_Device_FriendlyName,&v); if(wcsstr(v.pwszVal,L"AV TO USB")) d=x; } if(!d){ puts("no card"); return 1; }
  IMMDevice_Activate(d,&IID_IAudioClient,CLSCTX_ALL,NULL,(void**)&ac); IAudioClient_GetMixFormat(ac,&wf); IAudioClient_GetDevicePeriod(ac,&dp,&mp); r=IAudioClient_Initialize(ac,AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_EVENTCALLBACK,0,0,wf,NULL); if(r){ printf("wasapi %08lx\n",r); return 1; } IAudioClient_GetBufferSize(ac,&bf); IAudioClient_SetEventHandle(ac,ev); IAudioClient_GetService(ac,&IID_IAudioCaptureClient,(void**)&cc);
  { REFERENCE_TIME sl=0; IAudioClient_GetStreamLatency(ac,&sl); printf("wasapi: %lu Hz %d ch, period %.1f ms, buffer %.1f ms, stated latency %.1f ms\n",wf->nSamplesPerSec,wf->nChannels,dp/1e4,bf*1000.0/wf->nSamplesPerSec,sl/1e4); }
  { WAVEFORMATEX f={WAVE_FORMAT_PCM,2,48000,192000,4,16,0}; int id=-1; for(i=0;i<waveInGetNumDevs();i++){ WAVEINCAPSA c; waveInGetDevCapsA(i,&c,sizeof c); if(strstr(c.szPname,"AV TO USB")) id=i; } if(waveInOpen(&w,id,&f,0,0,CALLBACK_NULL)){ puts("wavein"); return 1; } for(i=0;i<32;i++){ h[i].lpData=(char*)b[i]; h[i].dwBufferLength=1920; waveInPrepareHeader(w,&h[i],sizeof h[i]); waveInAddBuffer(w,&h[i],sizeof h[i]); } }
  T0=now(); waveInStart(w); IAudioClient_Start(ac);
  while(now()-T0<12){ static float x[48000]; UINT32 pk; WaitForSingleObject(ev,5);
    while(!IAudioCaptureClient_GetNextPacketSize(cc,&pk)&&pk){ BYTE *p; UINT32 fr; DWORD fl; UINT64 dpn,qpc; double t=now(); static float dc; IAudioCaptureClient_GetBuffer(cc,&p,&fr,&fl,&dpn,&qpc); for(i=0;i<fr;i++){ float v=((float*)p)[i*wf->nChannels]; if(!dc)dc=v; dc+=(v-dc)*0.002f; x[i]=v-dc; } put(wa,t,x,fr,wf->nSamplesPerSec); if(t-T0>2){ double l=t-qpc/1e7+0; tsum+=l; tn++; if(l>tmax)tmax=l; } IAudioCaptureClient_ReleaseBuffer(cc,fr); }
    while(h[wn].dwFlags&WHDR_DONE){ short *s=(short*)h[wn].lpData; double t=now(); int m=h[wn].dwBytesRecorded/4; static float dc; for(k=0;k<m;k++){ float v=s[k*2]/32768.0f; if(!dc)dc=v; dc+=(v-dc)*0.002f; x[k]=v-dc; } put(wb_,t,x,m,48000); h[wn].dwFlags&=~WHDR_DONE; waveInAddBuffer(w,&h[wn],sizeof h[wn]); wn=(wn+1)&31; } }
  printf("wasapi: first sample of a packet is %.0f ms old on average, %.0f at most, by the driver's own clock\nwavein arrives %.0f ms after wasapi\n",tsum/tn*1000,tmax*1000,lag(wa,wb_)); return 0; }
