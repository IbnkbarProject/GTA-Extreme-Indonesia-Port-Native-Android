#ifndef GTAIND_ASI_AI_ENGINE_H
#define GTAIND_ASI_AI_ENGINE_H

#include <atomic>
#include <cstdint>
#include <string>

namespace gtaind_ai {

struct InferRequest {
    std::string systemPrompt;
    std::string userPrompt;
    std::string gbnfGrammar;
    int32_t maxOutputTokens = 384;
    int32_t timeoutMs = 45000;
    bool enableThinking = false;
    int64_t jobId = 0;
};

struct InferResult {
    bool ok = false;
    bool cancelled = false;
    bool timedOut = false;
    std::string outputJson;
    std::string error;
    int64_t loadMs = 0;
    int64_t inferMs = 0;
    int32_t promptTokens = 0;
    int32_t generatedTokens = 0;
    int64_t peakRssKb = 0;
};

class Engine {
public:
    Engine();
    ~Engine();

    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    static const char *runtimeVersion();
    static int64_t readPeakRssKb();
    static std::string inspectGgufHeader(const std::string &path);

    bool loadModel(const std::string &path,
                   const std::string &expectedArch,
                   int32_t nThreads,
                   int32_t nCtx,
                   int32_t nBatch,
                   std::string &outError,
                   int64_t jobId = 0);

    void unloadModel();
    bool isLoaded() const;
    std::string loadedArch() const;
    int64_t lastLoadMs() const;

    void requestCancel();
    void requestCancelJob(int64_t jobId);
    InferResult inferJson(const InferRequest &req);

private:
    struct Impl;
    Impl *impl_;
};

} // namespace gtaind_ai

#endif // GTAIND_ASI_AI_ENGINE_H
