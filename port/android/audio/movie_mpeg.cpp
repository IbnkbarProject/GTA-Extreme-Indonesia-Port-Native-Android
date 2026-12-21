// Android DirectShow shim for the short user-supplied MPEG-1 logos.
// Shares the PC graph interface, events and RW quad with linux/movie/dshow_ffmpeg.cpp.
#include <stdio.h>
#include <stdint.h>
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"
#include "../../linux/platform/platform.h"

#include <windows.h>
#include <prerelease/dsound.h>
#include <prerelease/dshow.h>

#include <rwcore.h>
#include <deque>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <time.h>
#include <unistd.h>
#include <vector>

extern "C" {
extern const CLSID CLSID_FilterGraph = {0xe436ebb3, 0x524f, 0x11ce, {0x9f, 0x53, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
extern const IID IID_IGraphBuilder = {0x56a868a9, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
extern const IID IID_IMediaSeeking = {0x36b73880, 0xc2c8, 0x11cf, {0x8b, 0x46, 0x00, 0x80, 0x5f, 0x6c, 0xef, 0x60}};
extern const IID IID_IMediaControl = {0x56a868b1, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
extern const IID IID_IMediaEventEx = {0x56a868c0, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
extern const IID IID_IVideoWindow = {0x56a868b4, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
}

#define E_ABORT_ ((HRESULT)0x80004004L)

namespace {

bool traceMovie;

double MonotonicSeconds()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}

class Graph;
Graph *running;  // the graph PortDirectShowPump advances: the last one made (the game has one at a time)

class Graph : public IGraphBuilder, public IMediaControl, public IMediaEventEx, public IVideoWindow, public IMediaSeeking
{
    LONG refs;
    OAFilterState state;

    // the notify window (SetNotifyWindow) and the events for it
    OAHWND notifyWindow;
    long notifyMessage;
    bool notifyPending, completed;
    std::deque<long> events;

    OAHWND owner = 0;
    RwRaster *raster = NULL;
    plm_t *decoder = NULL;
    LPDIRECTSOUND8 sound = NULL;
    LPDIRECTSOUNDBUFFER buffer = NULL;
    double last = 0, elapsed = 0;
    int width = 0, height = 0;

public:
    Graph() : refs(1), state(State_Stopped), notifyWindow(0), notifyMessage(0),
              notifyPending(false), completed(false) { running = this; }
    ~Graph() {
        if (running == this) running = NULL;
        if (buffer) { buffer->Stop(); buffer->Release(); }
        if (sound) sound->Release();
        if (raster) RwRasterDestroy(raster);
        if (decoder) plm_destroy(decoder);
    }
    // ---- IUnknown: one object for all the interfaces ----

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object)
    {
        if (iid == IID_IUnknown || iid == IID_IGraphBuilder)
            *object = static_cast<IGraphBuilder *>(this);
        else if (iid == IID_IMediaControl)
            *object = static_cast<IMediaControl *>(this);
        else if (iid == IID_IMediaEventEx)
            *object = static_cast<IMediaEventEx *>(this);
        else if (iid == IID_IVideoWindow)
            *object = static_cast<IVideoWindow *>(this);
        else if (iid == IID_IMediaSeeking)
            *object = static_cast<IMediaSeeking *>(this);
        else {
            *object = NULL;
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() { return ++refs; }
    ULONG STDMETHODCALLTYPE Release()
    {
        ULONG left = --refs;
        if (!left)
            delete this;
        return left;
    }

    // ---- IGraphBuilder ----

    HRESULT STDMETHODCALLTYPE RenderFile(LPCWSTR wideFile, LPCWSTR)
    {
        if (decoder)
            return E_FAIL;
        std::string name;
        for (const WCHAR *c = wideFile; *c; c++)
            name += (char)*c;
        std::string path = ResolvePath(name.c_str());

        const char *safe = getenv("GTASA_PORT_SAFE_MODE");
        if (safe && *safe == '1') return E_FAIL;
        FILE *in = fopen(path.c_str(), "rb");
        if (!in) return E_FAIL;
        fseek(in, 0, SEEK_END);
        const long bytes = ftell(in);
        rewind(in);
        if (bytes < 32 || bytes > 16*1024*1024) { fclose(in); return E_FAIL; }
        decoder = plm_create_with_file(in, 1);
        if (!decoder) return E_FAIL;
        width = plm_get_width(decoder);
        height = plm_get_height(decoder);
        if (width <= 0 || height <= 0 || width > 1920 || height > 1080 ||
            (width | height) & 1 || plm_get_framerate(decoder) <= 0) return E_FAIL;
        plm_set_audio_enabled(decoder, 0);
        plm_set_video_decode_callback(decoder, [](plm_t *, plm_frame_t *frame, void *user) {
            static_cast<Graph*>(user)->DrawFrame(frame);
        }, this);
        const char *audio = getenv("GTASA_PORT_AUDIO");
        if (!audio || (!strcmp(audio, "on") || !strcmp(audio, "1"))) LoadSound(path.c_str());
        fprintf(stderr, "[intro] %s %dx%d MP2=%s\n", name.c_str(), width, height, buffer ? "ready" : "silent");
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Run() {
        if (!decoder) return E_FAIL;
        if (state != State_Running) {
            last = MonotonicSeconds();
            if (buffer) buffer->Play(0, 0, 0);
            state = State_Running;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Pause() {
        if (buffer) buffer->Stop();
        state = State_Paused;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Stop() { Pause(); state = State_Stopped; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetState(LONG, OAFilterState *out)
    {
        *out = state;
        return S_OK;
    }

    // ---- IMediaEventEx ----

    HRESULT STDMETHODCALLTYPE GetEvent(long *code, LONG_PTR *param1, LONG_PTR *param2, long)
    {
        if (events.empty())
            return E_ABORT_;
        *code = events.front();
        events.pop_front();
        *param1 = 0;
        *param2 = 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE FreeEventParams(long, LONG_PTR, LONG_PTR) { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetNotifyWindow(OAHWND window, long message, LONG_PTR)
    {
        notifyWindow = window;
        notifyMessage = message;
        notifyPending = window && !events.empty();
        return S_OK;
    }

    // ---- IVideoWindow: the frames go to the owner's client area, whatever its size ----

    HRESULT STDMETHODCALLTYPE put_WindowStyle(long) { return S_OK; }
    HRESULT STDMETHODCALLTYPE put_Owner(OAHWND window)
    {
        owner = window;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE put_MessageDrain(OAHWND) { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetWindowPosition(long, long, long, long) { return S_OK; }


    UINT Pump() {
        if (state == State_Running && !completed) {
            double now = MonotonicSeconds();
            double dt = now - last;
            last = now;
            elapsed += dt;
            plm_decode(decoder, dt > 0.25 ? 0.25 : dt);
            if (plm_has_ended(decoder) || elapsed > 12.0) {
                completed = true;
                events.push_back(EC_COMPLETE);
                notifyPending = notifyWindow != 0;
            } else usleep(2000);
        }
        if (notifyPending) { notifyPending = false; return (UINT)notifyMessage; }
        return 0;
    }

private:
    void LoadSound(const char *path) {
        plm_t *audio = plm_create_with_filename(path);
        if (!audio) return;
        plm_set_video_enabled(audio, 0);
        int sampleRate = plm_get_samplerate(audio);
        std::vector<int16_t> pcm;
        while (sampleRate > 0 && sampleRate <= 48000 && pcm.size() < (size_t)sampleRate * 24) {
            plm_samples_t *samples = plm_decode_audio(audio);
            if (!samples) break;
            for (unsigned i=0; i<samples->count*2; ++i) {
                float x = samples->interleaved[i];
                pcm.push_back((int16_t)(x >= 1 ? 32767 : x <= -1 ? -32768 : x * 32767));
            }
        }
        plm_destroy(audio);
        if (pcm.empty()) return;
        if (FAILED(DirectSoundCreate8(NULL, &sound, NULL))) {
            sound = NULL;
            return;
        }
        WAVEFORMATEX wave;
        memset(&wave, 0, sizeof(wave));
        wave.wFormatTag = WAVE_FORMAT_PCM;
        wave.nChannels = 2;
        wave.nSamplesPerSec = sampleRate;
        wave.wBitsPerSample = 16;
        wave.nBlockAlign = 4;
        wave.nAvgBytesPerSec = sampleRate * 4;
        DSBUFFERDESC desc;
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS;
        desc.dwBufferBytes = pcm.size() * sizeof(int16_t);
        desc.lpwfxFormat = &wave;
        if (FAILED(sound->CreateSoundBuffer(&desc, &buffer, NULL))) {
            buffer = NULL;
            sound->Release();
            sound = NULL;
        }

        if (!buffer) return;
        void *a = NULL, *b = NULL;
        DWORD na = 0, nb = 0;
        if (FAILED(buffer->Lock(0, desc.dwBufferBytes, &a, &na, &b, &nb, 0))) {
            buffer->Release(); buffer = NULL; return;
        }
        bool valid = a && na <= desc.dwBufferBytes && nb == desc.dwBufferBytes - na && (!nb || b);
        if (valid) {
            memcpy(a, pcm.data(), na);
            if (nb) memcpy(b, (char*)pcm.data() + na, nb);
        }
        if (FAILED(buffer->Unlock(a, na, b, nb)) || !valid) { buffer->Release(); buffer = NULL; }
    }
    void DrawFrame(plm_frame_t *shown)
    {
        RwCamera *camera = PortMainCamera();
        if (!camera)
            return;
        if ((int)shown->width != width || (int)shown->height != height) return;
        if (!raster) {
            raster = RwRasterCreate(width, height, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
            if (!raster)
                return;
        }
        RwUInt8 *pixels = RwRasterLock(raster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
        if (pixels) {
            // RenderWare's 8888 texels are R, G, B, A in memory here (RwRGBA), alpha opaque
            memset(pixels, 255, (size_t)RwRasterGetStride(raster) * height);
            plm_frame_to_rgba(shown, pixels, RwRasterGetStride(raster));
            RwRasterUnlock(raster);
        }

        RwRaster *target = RwCameraGetRaster(camera);
        float right = (float)RwRasterGetWidth(target), bottom = (float)RwRasterGetHeight(target);
        RwRGBA black = {0, 0, 0, 255};
        RwCameraClear(camera, &black, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);
        if (!RwCameraBeginUpdate(camera))
            return;
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, raster);

        float z = RwIm2DGetNearScreenZ(), recipZ = 1.0f / RwCameraGetNearClipPlane(camera);
        RwIm2DVertex quad[4];
        const float corners[4][4] = {{0, 0, 0, 0}, {0, bottom, 0, 1}, {right, bottom, 1, 1}, {right, 0, 1, 0}};
        for (int i = 0; i < 4; i++) {
            RwIm2DVertexSetScreenX(&quad[i], corners[i][0]);
            RwIm2DVertexSetScreenY(&quad[i], corners[i][1]);
            RwIm2DVertexSetScreenZ(&quad[i], z);
            RwIm2DVertexSetCameraZ(&quad[i], RwCameraGetNearClipPlane(camera));
            RwIm2DVertexSetRecipCameraZ(&quad[i], recipZ);
            RwIm2DVertexSetU(&quad[i], corners[i][2], recipZ);
            RwIm2DVertexSetV(&quad[i], corners[i][3], recipZ);
            RwIm2DVertexSetIntRGBA(&quad[i], 255, 255, 255, 255);
        }
        RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, quad, 4);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwCameraEndUpdate(camera);
        RwCameraShowRaster(camera, (void *)owner, 0);
    }
};

}  // namespace

// COM's object creation: the filter graph manager is the one class there is
extern "C" HRESULT WINAPI CoCreateInstance(REFCLSID clsid, IUnknown *, DWORD, REFIID iid, LPVOID *object)
{
    *object = NULL;
    if (clsid != CLSID_FilterGraph)
        return REGDB_E_CLASSNOTREG;
    traceMovie = getenv("GTASA_PORT_TRACE") != NULL;
    Graph *graph = new Graph;
    HRESULT result = graph->QueryInterface(iid, object);
    graph->Release();
    return result;
}

UINT PortDirectShowPump() { return running ? running->Pump() : 0; }
