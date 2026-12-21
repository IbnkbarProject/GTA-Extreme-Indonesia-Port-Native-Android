#include "asi_ai_engine.h"

#include "llama.h"

#include <android/log.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

#define AI_LOG_TAG "gtaind-asi-ai"

namespace gtaind_ai {

namespace {

// Strict default GBNF grammar matching AsiProfileValidator schema v1.
const char *kDefaultJsonGrammar = R"GBNF(
root   ::= "{" ws "\"schema\":" ws "1" ws "," ws "\"category\":" ws string ws "," ws "\"suggestions\":" ws suggestions ws "," ws "\"unresolved\":" ws strlist ws "}" ws
suggestions ::= "[" ws (suggestion (ws "," ws suggestion)*)? ws "]"
suggestion  ::= "{" ws "\"capability\":" ws string ws "," ws "\"evidence\":" ws strlist ws "," ws "\"mapping\":" ws string ws "}"
strlist ::= "[" ws (string (ws "," ws string)*)? ws "]"
string  ::= "\"" char* "\""
char    ::= [^"\\\x00-\x1F] | "\\" (["\\/bfnrt] | "u" [0-9a-fA-F]{4})
ws      ::= ([ \t\n\r]*)
)GBNF";

struct AbortState {
    std::atomic<int64_t> *cancelledUpToJobId;
    int64_t jobId;
    int64_t deadlineMs;
    std::atomic<bool> timedOut;
};

int64_t nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

bool isCancelledFor(const std::atomic<int64_t> *cancelledUpToJobId, int64_t jobId) {
    if (!cancelledUpToJobId || jobId <= 0) {
        return false;
    }
    return cancelledUpToJobId->load(std::memory_order_acquire) >= jobId;
}

bool abortCallback(void *data) {
    auto *st = static_cast<AbortState *>(data);
    if (!st) {
        return false;
    }
    if (isCancelledFor(st->cancelledUpToJobId, st->jobId)) {
        return true;
    }
    if (st->deadlineMs > 0 && nowMs() >= st->deadlineMs) {
        st->timedOut.store(true, std::memory_order_relaxed);
        return true;
    }
    return false;
}

struct LoadProgressState {
    std::atomic<int64_t> *cancelledUpToJobId;
    int64_t jobId;
};

bool loadProgressCallback(float /*progress*/, void *userData) {
    auto *st = static_cast<LoadProgressState *>(userData);
    if (!st) {
        return true;
    }
    // Returning false immediately aborts llama_model_load_from_file()
    return !isCancelledFor(st->cancelledUpToJobId, st->jobId);
}

std::string buildPrompt(const std::string &arch, const InferRequest &req) {
    std::string p;
    p.reserve(req.systemPrompt.size() + req.userPrompt.size() + 256);
    // Qwen2.5-Coder and Qwen3 both use ChatML markers.
    p += "<|im_start|>system\n";
    p += req.systemPrompt;
    p += "<|im_end|>\n<|im_start|>user\n";
    p += req.userPrompt;
    p += "<|im_end|>\n<|im_start|>assistant\n";
    if (arch == "qwen3" && !req.enableThinking) {
        // Non-thinking prefill avoids spending RAM/latency on internal chain-of-thought.
        p += "<think>\n\n</think>\n";
    }
    return p;
}

std::string stripThinkBlock(const std::string &raw) {
    const std::string closeTag = "</think>";
    size_t pos = raw.find(closeTag);
    if (pos != std::string::npos) {
        return raw.substr(pos + closeTag.size());
    }
    return raw;
}

} // namespace

struct Engine::Impl {
    std::mutex mutex;
    llama_model *model = nullptr;
    llama_context *ctx = nullptr;
    const llama_vocab *vocab = nullptr;
    std::string arch;
    int32_t nCtx = 0;
    int32_t nBatch = 256;
    int64_t lastLoadMs = 0;
    // EOL 73 P06: monotonic job-id cancellation watermarks (never reset to false by loadModel/inferJson,
    // eliminating lost-cancellation races between cancel() and load/prefill/generation).
    std::atomic<int64_t> cancelledUpToJobId{0};
    std::atomic<int64_t> lastAssignedJobId{0};
    bool backendReady = false;

    int64_t resolveJobId(int64_t requested) {
        if (requested > 0) {
            int64_t prev = lastAssignedJobId.load(std::memory_order_relaxed);
            while (requested > prev &&
                   !lastAssignedJobId.compare_exchange_weak(prev, requested, std::memory_order_acq_rel)) {
            }
            return requested;
        }
        return lastAssignedJobId.fetch_add(1, std::memory_order_acq_rel) + 1;
    }

    void advanceCancelWatermark(int64_t upToJobId) {
        int64_t prev = cancelledUpToJobId.load(std::memory_order_acquire);
        while (upToJobId > prev &&
               !cancelledUpToJobId.compare_exchange_weak(prev, upToJobId, std::memory_order_acq_rel)) {
        }
    }

    void ensureBackend() {
        if (!backendReady) {
            llama_backend_init();
            backendReady = true;
        }
    }

    void freeHandles() {
        if (ctx) {
            llama_free(ctx);
            ctx = nullptr;
        }
        if (model) {
            llama_model_free(model);
            model = nullptr;
        }
        vocab = nullptr;
        arch.clear();
        nCtx = 0;
    }
};

Engine::Engine() : impl_(new Impl()) {}

Engine::~Engine() {
    unloadModel();
    if (impl_->backendReady) {
        llama_backend_free();
    }
    delete impl_;
}

const char *Engine::runtimeVersion() {
    return "llama.cpp-b13540-arm64-cpu";
}

int64_t Engine::readPeakRssKb() {
    FILE *f = std::fopen("/proc/self/status", "r");
    if (!f) {
        return 0;
    }
    char line[256];
    int64_t hwm = 0;
    while (std::fgets(line, sizeof(line), f)) {
        if (std::strncmp(line, "VmHWM:", 6) == 0) {
            hwm = std::strtoll(line + 6, nullptr, 10);
            break;
        }
    }
    std::fclose(f);
    return hwm;
}

std::string Engine::inspectGgufHeader(const std::string &path) {
    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) {
        return "{\"valid\":false,\"error\":\"cannot_open\"}";
    }
    uint8_t head[24] = {0};
    size_t n = std::fread(head, 1, sizeof(head), f);
    std::fclose(f);
    if (n < 24 || head[0] != 'G' || head[1] != 'G' || head[2] != 'U' || head[3] != 'F') {
        return "{\"valid\":false,\"error\":\"bad_magic\"}";
    }
    uint32_t ver = (uint32_t)head[4] | ((uint32_t)head[5] << 8)
                 | ((uint32_t)head[6] << 16) | ((uint32_t)head[7] << 24);
    uint64_t tensors = 0;
    uint64_t kvs = 0;
    for (int i = 0; i < 8; i++) {
        tensors |= ((uint64_t)head[8 + i]) << (8 * i);
        kvs |= ((uint64_t)head[16 + i]) << (8 * i);
    }
    if (ver < 2 || ver > 3 || tensors == 0 || tensors > 100000) {
        return "{\"valid\":false,\"error\":\"bad_header\"}";
    }
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "{\"valid\":true,\"version\":%u,\"tensors\":%llu,\"kv\":%llu}",
                  ver, (unsigned long long)tensors, (unsigned long long)kvs);
    return std::string(buf);
}

bool Engine::loadModel(const std::string &path,
                       const std::string &expectedArch,
                       int32_t nThreads,
                       int32_t nCtx,
                       int32_t nBatch,
                       std::string &outError,
                       int64_t jobId) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    const int64_t activeJob = impl_->resolveJobId(jobId);
    if (isCancelledFor(&impl_->cancelledUpToJobId, activeJob)) {
        outError = "Pemuatan model dibatalkan.";
        return false;
    }
    impl_->freeHandles();
    impl_->ensureBackend();

    const int64_t t0 = nowMs();
    LoadProgressState loadProg{&impl_->cancelledUpToJobId, activeJob};
    llama_model_params mparams = llama_model_default_params();
    mparams.n_gpu_layers = 0; // CPU-only for stability across Android GPUs
    mparams.load_mode = LLAMA_LOAD_MODE_MMAP; // mmap without mlock so low-memory phones can reclaim pages
    mparams.progress_callback = loadProgressCallback;
    mparams.progress_callback_user_data = &loadProg;

    llama_model *model = llama_model_load_from_file(path.c_str(), mparams);
    if (!model) {
        outError = isCancelledFor(&impl_->cancelledUpToJobId, activeJob)
                       ? "Pemuatan model dibatalkan."
                       : "Gagal memuat model GGUF.";
        return false;
    }
    if (isCancelledFor(&impl_->cancelledUpToJobId, activeJob)) {
        llama_model_free(model);
        outError = "Pemuatan model dibatalkan.";
        return false;
    }

    char archBuf[128] = {0};
    int32_t archLen = llama_model_meta_val_str(model, "general.architecture", archBuf, sizeof(archBuf));
    std::string detectedArch = archLen > 0 ? std::string(archBuf) : "";
    if (!expectedArch.empty() && !detectedArch.empty() && detectedArch != expectedArch) {
        llama_model_free(model);
        outError = "Arsitektur GGUF tidak cocok: " + detectedArch;
        return false;
    }

    const int32_t safeThreads = std::max<int32_t>(1, std::min<int32_t>(nThreads, 4));
    const int32_t safeCtx = std::max<int32_t>(512, std::min<int32_t>(nCtx, 4096));
    const int32_t safeBatch = std::max<int32_t>(64, std::min<int32_t>(nBatch, 512));

    llama_context_params cparams = llama_context_default_params();
    cparams.n_ctx = (uint32_t)safeCtx;
    cparams.n_batch = (uint32_t)safeBatch;
    cparams.n_ubatch = (uint32_t)std::min<int32_t>(safeBatch, 256);
    cparams.n_threads = safeThreads;
    cparams.n_threads_batch = safeThreads;

    llama_context *ctx = llama_init_from_model(model, cparams);
    if (!ctx) {
        llama_model_free(model);
        outError = "Gagal membuat konteks inferensi (memori tidak cukup?).";
        return false;
    }

    impl_->model = model;
    impl_->ctx = ctx;
    impl_->vocab = llama_model_get_vocab(model);
    impl_->arch = detectedArch.empty() ? expectedArch : detectedArch;
    impl_->nCtx = safeCtx;
    impl_->nBatch = safeBatch;
    impl_->lastLoadMs = nowMs() - t0;

    __android_log_print(ANDROID_LOG_INFO, AI_LOG_TAG, "loaded arch=%s ctx=%d threads=%d loadMs=%lld rssKb=%lld",
                        impl_->arch.c_str(), safeCtx, safeThreads,
                        (long long)impl_->lastLoadMs, (long long)readPeakRssKb());
    return true;
}

void Engine::unloadModel() {
    requestCancel();
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->freeHandles();
    __android_log_print(ANDROID_LOG_INFO, AI_LOG_TAG, "unloaded model rssKb=%lld", (long long)readPeakRssKb());
}

bool Engine::isLoaded() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->model != nullptr && impl_->ctx != nullptr;
}

std::string Engine::loadedArch() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->arch;
}

int64_t Engine::lastLoadMs() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->lastLoadMs;
}

void Engine::requestCancel() {
    const int64_t target = impl_->lastAssignedJobId.load(std::memory_order_acquire);
    if (target > 0) {
        impl_->advanceCancelWatermark(target);
    }
}

void Engine::requestCancelJob(int64_t jobId) {
    if (jobId > 0) {
        impl_->advanceCancelWatermark(jobId);
    } else {
        requestCancel();
    }
}

InferResult Engine::inferJson(const InferRequest &req) {
    InferResult res;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    const int64_t activeJob = impl_->resolveJobId(req.jobId);
    if (isCancelledFor(&impl_->cancelledUpToJobId, activeJob)) {
        res.cancelled = true;
        res.error = "Inferensi dibatalkan.";
        return res;
    }
    if (!impl_->model || !impl_->ctx || !impl_->vocab) {
        res.error = "Model belum dimuat.";
        return res;
    }
    const int64_t startMs = nowMs();
    const int32_t safeTimeout = std::max<int32_t>(5000, std::min<int32_t>(req.timeoutMs, 180000));
    AbortState abortState{&impl_->cancelledUpToJobId, activeJob, startMs + safeTimeout, false};
    llama_set_abort_callback(impl_->ctx, abortCallback, &abortState);

    llama_memory_clear(llama_get_memory(impl_->ctx), true);

    const std::string prompt = buildPrompt(impl_->arch, req);
    const int32_t maxTokens = std::max<int32_t>(32, std::min<int32_t>(req.maxOutputTokens, 768));

    // Tokenize prompt
    int32_t nNeeded = -llama_tokenize(impl_->vocab, prompt.c_str(), (int32_t)prompt.size(),
                                      nullptr, 0, true, true);
    if (nNeeded <= 0) {
        llama_set_abort_callback(impl_->ctx, nullptr, nullptr);
        res.error = "Gagal melakukan tokenisasi prompt.";
        return res;
    }
    if (nNeeded + maxTokens + 8 > impl_->nCtx) {
        llama_set_abort_callback(impl_->ctx, nullptr, nullptr);
        res.error = "Prompt melebihi batas konteks model.";
        return res;
    }

    std::vector<llama_token> tokens((size_t)nNeeded);
    int32_t nTok = llama_tokenize(impl_->vocab, prompt.c_str(), (int32_t)prompt.size(),
                                  tokens.data(), (int32_t)tokens.size(), true, true);
    if (nTok < 0) {
        llama_set_abort_callback(impl_->ctx, nullptr, nullptr);
        res.error = "Tokenisasi gagal.";
        return res;
    }
    tokens.resize((size_t)nTok);
    res.promptTokens = nTok;

    llama_batch_ext *batch = llama_batch_ext_init(impl_->ctx);
    if (!batch) {
        llama_set_abort_callback(impl_->ctx, nullptr, nullptr);
        res.error = "Gagal alokasi batch inferensi.";
        return res;
    }

    // Prefill in chunks honoring cancel and timeout
    llama_pos pos = 0;
    for (int32_t offset = 0; offset < nTok; offset += impl_->nBatch) {
        if (abortCallback(&abortState)) {
            res.cancelled = isCancelledFor(&impl_->cancelledUpToJobId, activeJob);
            res.timedOut = abortState.timedOut.load(std::memory_order_relaxed);
            res.error = res.timedOut ? "Waktu inferensi habis." : "Inferensi dibatalkan.";
            llama_batch_ext_free(batch);
            llama_set_abort_callback(impl_->ctx, nullptr, nullptr);
            return res;
        }
        llama_batch_ext_clear(batch);
        const int32_t chunkEnd = std::min<int32_t>(nTok, offset + impl_->nBatch);
        for (int32_t i = offset; i < chunkEnd; i++) {
            int32_t idx = llama_batch_ext_add_token(batch, 0, tokens[(size_t)i]);
            if (idx < 0) {
                llama_batch_ext_free(batch);
                llama_set_abort_callback(impl_->ctx, nullptr, nullptr);
                res.error = "Batch penuh saat prefill.";
                return res;
            }
            llama_pos p = pos++;
            llama_batch_ext_set_pos(batch, idx, &p);
            if (i == chunkEnd - 1 && chunkEnd == nTok) {
                llama_batch_ext_set_output_logits(batch, idx, true);
            }
        }
        int32_t rc = llama_process(impl_->ctx, LLAMA_PROCESS_TYPE_DECODE, batch);
        if (rc != 0) {
            res.cancelled = isCancelledFor(&impl_->cancelledUpToJobId, activeJob);
            res.timedOut = abortState.timedOut.load(std::memory_order_relaxed);
            res.error = rc == 2 ? (res.timedOut ? "Waktu inferensi habis." : "Inferensi dibatalkan.")
                                : "Kesalahan decode prefill.";
            llama_batch_ext_free(batch);
            llama_set_abort_callback(impl_->ctx, nullptr, nullptr);
            return res;
        }
    }

    // Grammar-constrained greedy sampler for deterministic structured JSON output
    llama_sampler_chain_params sparams = llama_sampler_chain_default_params();
    llama_sampler *sampler = llama_sampler_chain_init(sparams);
    const char *grammar = req.gbnfGrammar.empty() ? kDefaultJsonGrammar : req.gbnfGrammar.c_str();
    llama_sampler *grm = llama_sampler_init_grammar(impl_->vocab, grammar, "root");
    if (grm) {
        llama_sampler_chain_add(sampler, grm);
    }
    llama_sampler_chain_add(sampler, llama_sampler_init_greedy());

    std::string generated;
    generated.reserve(512);
    char pieceBuf[256];

    for (int32_t step = 0; step < maxTokens; step++) {
        if (abortCallback(&abortState)) {
            res.cancelled = isCancelledFor(&impl_->cancelledUpToJobId, activeJob);
            res.timedOut = abortState.timedOut.load(std::memory_order_relaxed);
            break;
        }
        llama_token next = llama_sampler_sample(sampler, impl_->ctx, -1);
        llama_sampler_accept(sampler, next);
        if (llama_vocab_is_eog(impl_->vocab, next)) {
            break;
        }
        int32_t nPiece = llama_token_to_piece(impl_->vocab, next, pieceBuf, sizeof(pieceBuf), 0, false);
        if (nPiece > 0) {
            generated.append(pieceBuf, (size_t)nPiece);
            if (generated.size() > 16384) {
                res.error = "Keluaran JSON melebihi batas keamanan.";
                break;
            }
        }
        res.generatedTokens++;

        llama_batch_ext_clear(batch);
        int32_t idx = llama_batch_ext_add_token(batch, 0, next);
        if (idx < 0) {
            res.error = "Gagal menambah token ke batch.";
            break;
        }
        llama_pos p = pos++;
        llama_batch_ext_set_pos(batch, idx, &p);
        llama_batch_ext_set_output_logits(batch, idx, true);
        int32_t rc = llama_process(impl_->ctx, LLAMA_PROCESS_TYPE_DECODE, batch);
        if (rc != 0) {
            res.cancelled = isCancelledFor(&impl_->cancelledUpToJobId, activeJob);
            res.timedOut = abortState.timedOut.load(std::memory_order_relaxed);
            if (rc != 2) {
                res.error = "Kesalahan decode token.";
            }
            break;
        }
    }

    llama_sampler_free(sampler);
    llama_batch_ext_free(batch);
    llama_set_abort_callback(impl_->ctx, nullptr, nullptr);

    res.loadMs = impl_->lastLoadMs;
    res.inferMs = nowMs() - startMs;
    res.peakRssKb = readPeakRssKb();
    res.outputJson = stripThinkBlock(generated);
    res.ok = !res.cancelled && !res.timedOut && res.error.empty() && !res.outputJson.empty();
    if (!res.ok && res.error.empty()) {
        res.error = res.timedOut ? "Waktu inferensi habis."
                  : res.cancelled ? "Inferensi dibatalkan."
                  : "Keluaran AI kosong.";
    }
    __android_log_print(ANDROID_LOG_INFO, AI_LOG_TAG,
                        "infer ok=%d promptTok=%d genTok=%d inferMs=%lld rssKb=%lld",
                        res.ok ? 1 : 0, res.promptTokens, res.generatedTokens,
                        (long long)res.inferMs, (long long)res.peakRssKb);
    return res;
}

} // namespace gtaind_ai
