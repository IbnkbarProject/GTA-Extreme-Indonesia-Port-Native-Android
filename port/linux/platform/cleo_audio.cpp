// See cleo_audio.h. The states and 3D factors are CLEO 4's (CSoundSystem.cpp):
// 3D streams are mono, with a reference distance of 1 and a rolloff of 0.3.
#include "cleo_audio.h"
#include "play_policy.h"
#include "platform.h"

#if defined(GTASA_CLEO_NO_AUDIO)

// a build without OpenAL: every load fails
int PortCleoAudioLoad(const char *, bool) { return 0; }
void PortCleoAudioRemove(int) {}
void PortCleoAudioSetState(int, int) {}
int PortCleoAudioGetState(int) { return -1; }
int PortCleoAudioGetLength(int) { return -1; }
float PortCleoAudioGetVolume(int) { return 0.0f; }
void PortCleoAudioSetVolume(int, float) {}
void PortCleoAudioSetLooped(int, bool) {}
void PortCleoAudioSetPosition(int, float, float, float) {}
void PortCleoAudioFollow(int, int, int) {}
void PortCleoAudioProcess(const float *, const float *, const float *, float, PortCleoAudioLocator) {}
void PortCleoAudioPause(int, bool) {}
int PortCleoAudioCount() { return 0; }
int PortCleoAudioReapEnded(bool) { return 0; }
void PortCleoAudioStopAll() {}

#else

#include "mod_formats.h"

#include <AL/al.h>
#include <AL/alc.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <map>
#include <vector>

// On Android the user track player (port/android/audio/usertracks_minimp3.cpp)
// already holds minimp3's code.
#if !defined(__ANDROID__)
#define MINIMP3_IMPLEMENTATION
#endif
#include "minimp3_ex.h"

#include <vorbis/vorbisfile.h>

#undef fopen
#undef fclose
#undef fread
#undef fseek
#undef ftell

namespace {

const int BUFFERS = 6;
const int BUFFERS_PER_SECOND = 4;
const size_t MAX_STREAMS = 64;
const long MAX_WAV_BYTES = 64 * 1024 * 1024;

// 16-bit interleaved samples from one file
struct Decoder {
    int channels;
    int rate;
    unsigned long long frames;  // whole length
    Decoder() : channels(0), rate(0), frames(0) {}
    virtual ~Decoder() {}
    virtual size_t Read(short *out, size_t count) = 0;  // frames
    virtual void Rewind() = 0;
};

struct Mp3Decoder : Decoder {
    mp3dec_ex_t mp3;
    bool Open(const char *path)
    {
        if (mp3dec_ex_open(&mp3, path, MP3D_SEEK_TO_SAMPLE))
            return false;
        channels = mp3.info.channels;
        rate = mp3.info.hz;
        if (channels < 1 || channels > 2 || rate <= 0 || mp3.samples == 0)
        {
            mp3dec_ex_close(&mp3);
            channels = 0;
            return false;
        }
        frames = mp3.samples / channels;
        return true;
    }
    ~Mp3Decoder()
    {
        if (channels)
            mp3dec_ex_close(&mp3);
    }
    size_t Read(short *out, size_t count) { return mp3dec_ex_read(&mp3, out, count * channels) / channels; }
    void Rewind() { mp3dec_ex_seek(&mp3, 0); }
};

struct OggDecoder : Decoder {
    OggVorbis_File vorbis;
    bool Open(const char *path)
    {
        if (ov_fopen(path, &vorbis) != 0)
            return false;
        vorbis_info *info = ov_info(&vorbis, -1);
        ogg_int64_t total = ov_pcm_total(&vorbis, -1);
        if (!info || info->channels < 1 || info->channels > 2 || info->rate <= 0 || total <= 0)
        {
            ov_clear(&vorbis);
            return false;
        }
        channels = info->channels;
        rate = (int)info->rate;
        frames = (unsigned long long)total;
        return true;
    }
    ~OggDecoder()
    {
        if (channels)
            ov_clear(&vorbis);
    }
    size_t Read(short *out, size_t count)
    {
        size_t done = 0;
        int section = 0;
        while (done < count)
        {
            long bytes = ov_read(&vorbis, (char *)(out + done * channels), (int)((count - done) * channels * 2), 0, 2, 1,
                                 &section);
            if (bytes <= 0)
                break;
            done += (size_t)bytes / (channels * 2);
        }
        return done;
    }
    void Rewind() { ov_pcm_seek(&vorbis, 0); }
};

struct WavDecoder : Decoder {
    modformats::Sound sound;
    size_t at;
    bool Open(const char *path)
    {
        FILE *file = fopen(path, "rb");
        if (!file)
            return false;
        fseek(file, 0, SEEK_END);
        long size = ftell(file);
        rewind(file);
        std::vector<unsigned char> data;
        if (size > 0 && size <= MAX_WAV_BYTES)
        {
            data.resize((size_t)size);
            if (fread(&data[0], 1, data.size(), file) != data.size())
                data.clear();
        }
        fclose(file);
        const char *why = "";
        if (data.empty() || !modformats::DecodeWav(&data[0], data.size(), sound, why))
            return false;
        channels = 1;
        rate = sound.rate;
        frames = sound.samples.size();
        at = 0;
        return true;
    }
    size_t Read(short *out, size_t count)
    {
        size_t n = sound.samples.size() - at;
        if (n > count)
            n = count;
        if (n)
            memcpy(out, &sound.samples[at], n * sizeof(short));
        at += n;
        return n;
    }
    void Rewind() { at = 0; }
};

template <class T> Decoder *TryOpen(const char *path)
{
    T *decoder = new T;
    if (decoder->Open(path))
        return decoder;
    delete decoder;
    return NULL;
}

// by the file's first bytes, since mods misname their files
Decoder *OpenDecoder(const char *path)
{
    char magic[4] = {0};
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    size_t n = fread(magic, 1, sizeof(magic), file);
    fclose(file);
    if (n == 4 && memcmp(magic, "OggS", 4) == 0)
        return TryOpen<OggDecoder>(path);
    if (n == 4 && memcmp(magic, "RIFF", 4) == 0)
        return TryOpen<WavDecoder>(path);
    return TryOpen<Mp3Decoder>(path);
}

enum State { ENDED, PLAYING, PAUSED };  // ENDED is also a new stream

struct Stream {
    Decoder *decoder;
    ALuint source;
    ALuint buffers[BUFFERS];
    std::vector<ALuint> idle;
    bool is3d;
    bool looped;
    bool drained;  // the decoder has no more
    State state;
    unsigned long long endedAtNs = 0;
    float volume;
    int followKind;
    int followEntity;
};

pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
std::map<int, Stream *> gStreams;
int gNextHandle = 1;
int gPause;
float gGameVolume = 1.0f;
ALCcontext *gContext;

struct Locked {
    Locked() { pthread_mutex_lock(&gLock); }
    ~Locked() { pthread_mutex_unlock(&gLock); }
};

Stream *Find(int handle)
{
    std::map<int, Stream *>::iterator it = gStreams.find(handle);
    return it == gStreams.end() ? NULL : it->second;
}

// the game's context, or NULL; a new one has none of the old one's names
ALCcontext *Context()
{
    ALCcontext *context = alcGetCurrentContext();
    if (context != gContext)
    {
        for (std::map<int, Stream *>::iterator it = gStreams.begin(); it != gStreams.end(); ++it)
        {
            delete it->second->decoder;
            delete it->second;
        }
        gStreams.clear();
        gContext = context;
    }
    return context;
}

void ApplyGain(Stream *stream)
{
    float gain = stream->volume * gGameVolume;
    alSourcef(stream->source, AL_GAIN, gain < 0.0f ? 0.0f : gain > 1.0f ? 1.0f : gain);
}

// Decodes and queues one buffer; false at the end of the stream
bool Fill(Stream *stream, ALuint buffer)
{
    Decoder *decoder = stream->decoder;
    size_t want = (size_t)decoder->rate / BUFFERS_PER_SECOND;
    std::vector<short> samples(want * decoder->channels);
    size_t got = 0;
    int rewinds = 0;
    while (got < want)
    {
        size_t n = decoder->Read(&samples[got * decoder->channels], want - got);
        got += n;
        if (n == 0)
        {
            if (!stream->looped || ++rewinds > 1)
                break;
            decoder->Rewind();
        }
        else
        {
            rewinds = 0;
        }
    }
    if (got == 0)
        return false;

    int channels = decoder->channels;
    // only mono sources are placed in the world
    if (stream->is3d && channels == 2)
    {
        for (size_t i = 0; i < got; i++)
            samples[i] = (short)(((int)samples[i * 2] + samples[i * 2 + 1]) / 2);
        channels = 1;
    }
    alBufferData(buffer, channels == 2 ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16, &samples[0],
                 (ALsizei)(got * channels * sizeof(short)), decoder->rate);
    alSourceQueueBuffers(stream->source, 1, &buffer);
    return true;
}

void Refill(Stream *stream)
{
    ALint processed = 0;
    alGetSourcei(stream->source, AL_BUFFERS_PROCESSED, &processed);
    while (processed-- > 0)
    {
        ALuint buffer = 0;
        alSourceUnqueueBuffers(stream->source, 1, &buffer);
        stream->idle.push_back(buffer);
    }
    while (!stream->drained && !stream->idle.empty())
    {
        if (!Fill(stream, stream->idle.back()))
        {
            stream->drained = true;
            break;
        }
        stream->idle.pop_back();
    }
}

// empties the queue and goes back to the start
void Rewind(Stream *stream)
{
    alSourceStop(stream->source);
    alSourcei(stream->source, AL_BUFFER, 0);
    stream->idle.assign(stream->buffers, stream->buffers + BUFFERS);
    stream->decoder->Rewind();
    stream->drained = false;
}

// makes a PLAYING stream's source run, or starts it again after the game stalled
void Run(Stream *stream)
{
    if (stream->state != PLAYING || gPause)
        return;
    Refill(stream);
    ALint queued = 0, status = 0;
    alGetSourcei(stream->source, AL_BUFFERS_QUEUED, &queued);
    alGetSourcei(stream->source, AL_SOURCE_STATE, &status);
    if (queued == 0 && stream->drained)
    {
        stream->state = ENDED;
        stream->endedAtNs = PortNanoseconds();
        return;
    }
    if (status != AL_PLAYING && queued > 0)
        alSourcePlay(stream->source);
}

void Destroy(Stream *stream)
{
    alSourceStop(stream->source);
    alSourcei(stream->source, AL_BUFFER, 0);
    alDeleteSources(1, &stream->source);
    alDeleteBuffers(BUFFERS, stream->buffers);
    delete stream->decoder;
    delete stream;
}

}  // namespace

static int ReapLocked(bool force)
{
    bool pressure = gStreams.size() >= MAX_STREAMS / 2;
    if (!pressure && !force) return 0;
    unsigned long long now = PortNanoseconds();
    int count = 0;
    for (std::map<int, Stream *>::iterator it = gStreams.begin(); it != gStreams.end(); ) {
        Stream *s = it->second;
        if (PortShouldReap(s->state == ENDED, s->looped, s->endedAtNs, now, force, pressure)) {
            Destroy(s);
            gStreams.erase(it++);
            ++count;
        } else ++it;
    }
    return count;
}

int PortCleoAudioCount()
{
    Locked lock;
    return (int)gStreams.size();
}

int PortCleoAudioReapEnded(bool force)
{
    Locked lock;
    return Context() ? ReapLocked(force) : 0;
}

int PortCleoAudioLoad(const char *path, bool is3d)
{
    Locked lock;
    if (!Context())
        return 0;
    ReapLocked(false);
    if (gStreams.size() >= MAX_STREAMS)
    {
        fprintf(stderr, "[cleo] audio: %d streams are already loaded, %s is not\n", (int)gStreams.size(), path);
        return 0;
    }
    Decoder *decoder = OpenDecoder(path);
    if (!decoder)
        return 0;

    Stream *stream = new Stream;
    stream->decoder = decoder;
    stream->is3d = is3d;
    stream->looped = false;
    stream->drained = false;
    stream->state = ENDED;
    stream->volume = 1.0f;
    stream->followKind = PORT_CLEO_FOLLOW_NOTHING;
    stream->followEntity = 0;

    alGetError();
    alGenSources(1, &stream->source);
    if (alGetError() != AL_NO_ERROR)
    {
        delete decoder;
        delete stream;
        return 0;
    }
    alGenBuffers(BUFFERS, stream->buffers);
    stream->idle.assign(stream->buffers, stream->buffers + BUFFERS);
    if (is3d)
    {
        alSourcei(stream->source, AL_SOURCE_RELATIVE, AL_FALSE);
        alSourcef(stream->source, AL_REFERENCE_DISTANCE, 1.0f);
        alSourcef(stream->source, AL_ROLLOFF_FACTOR, 0.3f);
    }
    else
    {
        alSourcei(stream->source, AL_SOURCE_RELATIVE, AL_TRUE);
        alSourcef(stream->source, AL_ROLLOFF_FACTOR, 0.0f);
    }
    alSource3f(stream->source, AL_POSITION, 0.0f, 0.0f, 0.0f);
    ApplyGain(stream);

    int handle = gNextHandle++;
    gStreams[handle] = stream;
    return handle;
}

void PortCleoAudioRemove(int handle)
{
    Locked lock;
    if (!Context())
        return;
    Stream *stream = Find(handle);
    if (!stream)
        return;
    Destroy(stream);
    gStreams.erase(handle);
}

void PortCleoAudioSetState(int handle, int action)
{
    Locked lock;
    if (!Context())
        return;
    Stream *stream = Find(handle);
    if (!stream)
        return;
    switch (action)
    {
    case 0:  // stop: paused at the start, as CLEO's is
        Rewind(stream);
        stream->state = PAUSED;
        break;
    case 1:
        Rewind(stream);
        stream->state = PLAYING;
        Run(stream);
        break;
    case 2:
        alSourcePause(stream->source);
        stream->state = PAUSED;
        break;
    case 3:
        if (stream->state == ENDED)
            Rewind(stream);
        stream->state = PLAYING;
        Run(stream);
        break;
    }
}

int PortCleoAudioGetState(int handle)
{
    Locked lock;
    Stream *stream = Context() ? Find(handle) : NULL;
    if (!stream)
        return -1;
    return stream->state == PLAYING ? 1 : stream->state == PAUSED ? 2 : -1;
}

int PortCleoAudioGetLength(int handle)
{
    Locked lock;
    Stream *stream = Context() ? Find(handle) : NULL;
    return stream ? (int)(stream->decoder->frames / stream->decoder->rate) : -1;
}

float PortCleoAudioGetVolume(int handle)
{
    Locked lock;
    Stream *stream = Context() ? Find(handle) : NULL;
    return stream ? stream->volume : 0.0f;
}

void PortCleoAudioSetVolume(int handle, float volume)
{
    Locked lock;
    Stream *stream = Context() ? Find(handle) : NULL;
    if (!stream)
        return;
    stream->volume = volume;
    ApplyGain(stream);
}

void PortCleoAudioSetLooped(int handle, bool looped)
{
    Locked lock;
    Stream *stream = Context() ? Find(handle) : NULL;
    if (stream)
        stream->looped = looped;
}

void PortCleoAudioSetPosition(int handle, float x, float y, float z)
{
    Locked lock;
    Stream *stream = Context() ? Find(handle) : NULL;
    if (!stream || !stream->is3d)
        return;
    stream->followKind = PORT_CLEO_FOLLOW_NOTHING;
    alSource3f(stream->source, AL_POSITION, x, y, z);
}

void PortCleoAudioFollow(int handle, int kind, int entity)
{
    Locked lock;
    Stream *stream = Context() ? Find(handle) : NULL;
    if (!stream || !stream->is3d)
        return;
    stream->followKind = kind;
    stream->followEntity = entity;
}

void PortCleoAudioProcess(const float position[3], const float forward[3], const float up[3], float gameVolume,
                          PortCleoAudioLocator locate)
{
    Locked lock;
    if (!Context() || gStreams.empty())
        return;
    // the game's own sources are all relative to the listener, so moving it is CLEO's alone
    ALfloat orientation[6] = {forward[0], forward[1], forward[2], up[0], up[1], up[2]};
    alListenerfv(AL_POSITION, position);
    alListenerfv(AL_ORIENTATION, orientation);

    bool volumeChanged = gameVolume != gGameVolume;
    gGameVolume = gameVolume;
    for (std::map<int, Stream *>::iterator it = gStreams.begin(); it != gStreams.end(); ++it)
    {
        Stream *stream = it->second;
        if (volumeChanged)
            ApplyGain(stream);
        if (stream->followKind != PORT_CLEO_FOLLOW_NOTHING)
        {
            float at[3];
            if (locate(stream->followKind, stream->followEntity, at))
                alSource3f(stream->source, AL_POSITION, at[0], at[1], at[2]);
            else
                stream->followKind = PORT_CLEO_FOLLOW_NOTHING;
        }
        Run(stream);
    }
    ReapLocked(false);
    alGetError();
}

void PortCleoAudioPause(int reason, bool paused)
{
    Locked lock;
    int before = gPause;
    gPause = paused ? gPause | reason : gPause & ~reason;
    if (!before == !gPause || !Context())
        return;
    for (std::map<int, Stream *>::iterator it = gStreams.begin(); it != gStreams.end(); ++it)
    {
        if (it->second->state != PLAYING)
            continue;
        if (gPause)
            alSourcePause(it->second->source);
        else
            Run(it->second);
    }
}

void PortCleoAudioStopAll()
{
    Locked lock;
    if (!Context())
        return;
    for (std::map<int, Stream *>::iterator it = gStreams.begin(); it != gStreams.end(); ++it)
        Destroy(it->second);
    gStreams.clear();
}

#endif  // GTASA_CLEO_NO_AUDIO
