// v1.1.0 (56) P05 (REG-246..249): the renderer's model requests while the camera is "in the sky".
//
// PC (Renderer.cpp ConstructRenderList): CRenderer::ms_bInTheSky is set with the player in a vehicle more than 50 m over
// the ground and 10 m over the buildings under the camera; ScanSectorList then never requests a model a visible entity
// lacks (ENTITY_STREAM_MODEL), and CStreaming::Update asks for LODs only above 50 m. PC's streaming memory keeps what
// was loaded below; a phone's budget evicts it, so over the city in a helicopter the buildings drop to their LODs and
// the ones with no LOD are not drawn at all (the user's "gedung hilang saat terbang"). The cause is read from the source;
// the device telemetry ([aerial], opt-in) is what confirms it.
//
// In the sky this policy lets the renderer request the models of the visible entities near the camera, and near where
// the vehicle will be in kLookAheadS seconds (a landing, a rooftop), bounded:
//   - kBudgetPerFrame new requests a frame (a model already loaded is only touched, so it is not evicted: no budget)
//   - none while the streaming memory is over kMemoryPressure of its budget
//   - the PC test must hold kEnterMs before the policy applies; below that the renderer is as on the ground, and it
//     leaves the sky at once (so a hover at the 50 m edge does not flap)
//   - the loading priority is not raised up there (it would hold back CStreaming::Update's LOD requests)
// Nothing else changes: the draw distance, the memory budget, the occlusion and the LOD rules are the game's.
// Standard C++98, no game headers.
#pragma once

namespace aerial_policy
{

const float kNearRadius = 140.0f;     // m (horizontal) around the camera
const float kAheadRadius = 110.0f;    // m around the look-ahead point
const float kLookAheadS = 2.5f;       // s of the vehicle's move
const float kMaxLookAhead = 220.0f;   // m
const int kBudgetPerFrame = 6;        // new model requests a frame in the sky
const float kMemoryPressure = 0.85f;  // of the streaming budget
const unsigned kEnterMs = 400;        // the PC test held this long before the policy applies

enum Answer
{
    GROUND = 0,      // not in the sky (or not long enough): as the game does
    NEAR,            // in the sky, near the camera: requested
    AHEAD,           // near the look-ahead point: requested
    TOUCH,           // loaded already: touched (no budget)
    FAR_AWAY,        // in the sky, far: not requested (PC's answer)
    NO_BUDGET,       // this frame's requests are spent
    MEMORY,          // the streaming memory is nearly full
    ANSWER_COUNT
};

inline const char *AnswerName(int a)
{
    static const char *const names[] = {"ground", "near", "ahead", "touch", "far", "budget", "memory"};
    return a >= 0 && a < ANSWER_COUNT ? names[a] : "?";
}

inline bool Requests(int a)
{
    return a == GROUND || a == NEAR || a == AHEAD || a == TOUCH;
}

struct Frame
{
    bool pcInTheSky;       // CRenderer::ms_bInTheSky as PC set it
    float camX, camY;      // the camera
    float velX, velY;      // the player's vehicle, m/s (0 on foot)
    long long memoryUsed;  // CStreaming::ms_memoryUsed
    long long memoryAvailable;
    unsigned long long nowMs;

    Frame() : pcInTheSky(false), camX(0), camY(0), velX(0), velY(0), memoryUsed(0), memoryAvailable(0), nowMs(0) {}
};

class Policy
{
public:
    Policy() { Reset(); }

    void Reset()
    {
        skySince_ = 0;
        active_ = false;
        pressure_ = false;
        budget_ = 0;
        camX_ = camY_ = aheadX_ = aheadY_ = 0.0f;
        for (int i = 0; i < ANSWER_COUNT; i++)
            counts_[i] = 0;
        enters_ = 0;
    }

    // once a frame, before the scan; true when the policy's state changed (entered or left the sky)
    bool Begin(const Frame &f)
    {
        bool was = active_;
        if (!f.pcInTheSky)
        {
            skySince_ = 0;
            active_ = false;
        }
        else
        {
            if (skySince_ == 0)
                skySince_ = f.nowMs ? f.nowMs : 1;
            active_ = f.nowMs >= skySince_ && f.nowMs - skySince_ >= kEnterMs;
        }
        if (active_ && !was)
            enters_++;
        budget_ = kBudgetPerFrame;
        pressure_ = f.memoryAvailable > 0 && (double)f.memoryUsed > (double)f.memoryAvailable * kMemoryPressure;
        camX_ = f.camX;
        camY_ = f.camY;
        float dx = f.velX * kLookAheadS, dy = f.velY * kLookAheadS;
        float len2 = dx * dx + dy * dy;
        if (len2 > kMaxLookAhead * kMaxLookAhead)
        {
            float scale = kMaxLookAhead / Sqrt(len2);
            dx *= scale;
            dy *= scale;
        }
        aheadX_ = f.camX + dx;
        aheadY_ = f.camY + dy;
        return active_ != was;
    }

    bool Active() const { return active_; }

    // the renderer's ENTITY_STREAM_MODEL for an entity at (x, y) whose model is (not) loaded
    int Decide(float x, float y, bool loaded)
    {
        int a = Answer(x, y, loaded);
        counts_[a]++;
        if (a == NEAR || a == AHEAD)
            budget_--;
        return a;
    }

    unsigned Count(int a) const { return a >= 0 && a < ANSWER_COUNT ? counts_[a] : 0; }
    unsigned Enters() const { return enters_; }
    void ClearCounts()
    {
        for (int i = 0; i < ANSWER_COUNT; i++)
            counts_[i] = 0;
    }
    float AheadX() const { return aheadX_; }
    float AheadY() const { return aheadY_; }

    // a square root by Newton's steps (no <math.h> for the host tests' C++98 -pedantic and the game's own maths)
    static float Sqrt(float v)
    {
        if (v <= 0.0f)
            return 0.0f;
        float r = v > 1.0f ? v : 1.0f;
        for (int i = 0; i < 24; i++)
            r = 0.5f * (r + v / r);
        return r;
    }

private:
    int Answer(float x, float y, bool loaded) const
    {
        if (!active_)
            return GROUND;
        bool near = Within(x, y, camX_, camY_, kNearRadius);
        bool ahead = !near && Within(x, y, aheadX_, aheadY_, kAheadRadius);
        if (!near && !ahead)
            return FAR_AWAY;
        if (loaded)
            return TOUCH;
        if (pressure_)
            return MEMORY;
        if (budget_ <= 0)
            return NO_BUDGET;
        return near ? NEAR : AHEAD;
    }

    static bool Within(float x, float y, float cx, float cy, float r)
    {
        float dx = x - cx, dy = y - cy;
        return dx * dx + dy * dy <= r * r;
    }

    unsigned long long skySince_;
    bool active_;
    bool pressure_;
    int budget_;
    float camX_, camY_, aheadX_, aheadY_;
    unsigned counts_[ANSWER_COUNT];
    unsigned enters_;
};

}  // namespace aerial_policy
