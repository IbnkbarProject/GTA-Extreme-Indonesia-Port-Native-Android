// CLEO's audio streams (0AAC-0ABC, 0AC0-0AC5) on the OpenAL context the game
// already opened (audio/dsound_openal.cpp): .mp3, .ogg and PCM .wav files.
// A stream's handle is never 0. Safe to call from any thread.
#pragma once

// why the streams are held back; a stream plays when no reason is left
enum
{
    PORT_CLEO_PAUSE_GAME = 1,   // the game's menu or a code pause
    PORT_CLEO_PAUSE_APP = 2,    // the Android activity is in the background
    PORT_CLEO_PAUSE_FOCUS = 4,  // the window lost the focus
};

// what a 3D stream follows
enum
{
    PORT_CLEO_FOLLOW_NOTHING,
    PORT_CLEO_FOLLOW_OBJECT,
    PORT_CLEO_FOLLOW_PED,
    PORT_CLEO_FOLLOW_VEHICLE,
};

// 0 when the file cannot be opened or there is no sound device
int PortCleoAudioLoad(const char *path, bool is3d);
void PortCleoAudioRemove(int handle);
void PortCleoAudioSetState(int handle, int action);  // 0 stop, 1 play from the start, 2 pause, 3 resume
int PortCleoAudioGetState(int handle);               // -1 not playing, 1 playing, 2 paused
int PortCleoAudioGetLength(int handle);              // seconds, -1 for no stream
float PortCleoAudioGetVolume(int handle);
void PortCleoAudioSetVolume(int handle, float volume);
void PortCleoAudioSetLooped(int handle, bool looped);
void PortCleoAudioSetPosition(int handle, float x, float y, float z);
void PortCleoAudioFollow(int handle, int kind, int entity);

// position of the entity a stream follows; false when it is gone
typedef bool (*PortCleoAudioLocator)(int kind, int entity, float position[3]);

// Once per frame while the game runs: the listener (the camera), the game's
// sound effects volume, followed entities and the streams' buffers.
void PortCleoAudioProcess(const float position[3], const float forward[3], const float up[3], float gameVolume,
                          PortCleoAudioLocator locate);

void PortCleoAudioPause(int reason, bool paused);
int PortCleoAudioCount();
int PortCleoAudioReapEnded(bool force);
void PortCleoAudioStopAll();
