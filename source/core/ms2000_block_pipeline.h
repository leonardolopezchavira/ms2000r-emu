#pragma once
// PERF-ASYNC-1 (2026-10-23): the machine on its own engine thread, a fixed latency ahead of the host - the scheme
// gearmulator's plugins use ("Latency (blocks)"): the host's audio thread only hands a block's input (MIDI with its
// sample positions, Audio In) to the engine and takes the output of a block the engine finished earlier, so its own
// cost is a copy, and a slow block on the engine (a program change, a JIT compile) is absorbed by the latency instead
// of becoming a dropout.
//
// The engine runs exactly the blocks the host had, in the same order, with the same events at the same offsets, so
// the output is the synchronous output delayed by `latency` frames, bit for bit (block_bench checks this).
//
// Threads: ONE producer/consumer (the host's audio thread: beginJob/addMidi/submit/read) and the engine thread.
// Nothing here allocates after prepare(). If the engine is late the host waits up to maxWait, then plays silence for
// what is missing and skips as many frames later (counted: underrunFrames), so the latency stays what was set.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#define MS2K_PIPE_RELAX() _mm_pause()
#elif defined(__aarch64__) || defined(_M_ARM64)
#define MS2K_PIPE_RELAX() __asm__ __volatile__("yield")
#else
#define MS2K_PIPE_RELAX() ((void)0)
#endif

namespace MS2000 {

class Ms2kBlockPipeline {
public:
    struct MidiEv { uint32_t pos; uint32_t len; uint32_t off; };   // pos: frame in the job; bytes at off
    struct Job {
        uint32_t frames = 0;
        std::vector<float> in[2], out[2];
        std::vector<MidiEv> midi;    uint32_t nMidi = 0;
        std::vector<uint8_t> bytes;  uint32_t nBytes = 0;
        std::vector<MidiEv> midiOut; uint32_t nMidiOut = 0;     // filled by the engine
        std::vector<uint8_t> outBytes; uint32_t nOutBytes = 0;
        bool hasInput = false;
        uint64_t gap = 0;            // frames of host blocks before this one that could not be queued (ring full)
        // engine side helper: one MIDI OUT message at a frame of this job
        bool addMidiOut(uint32_t pos, const uint8_t* d, uint32_t len) {
            if (nMidiOut >= midiOut.size() || nOutBytes + len > outBytes.size()) return false;
            midiOut[nMidiOut++] = { std::min(pos, frames ? frames - 1 : 0u), len, nOutBytes };
            std::memcpy(outBytes.data() + nOutBytes, d, len); nOutBytes += len;
            return true;
        }
    };
    using ProcessFn = std::function<void(Job&)>;
    using ThreadInitFn = std::function<void()>;

    ~Ms2kBlockPipeline() { stop(); }

    // maxFrames per job, nJobs ring slots, maxBytes MIDI bytes per job (SysEx included)
    void prepare(uint32_t maxFrames, uint32_t nJobs, uint32_t maxBytes) {
        stop();
        uint32_t n = 4; while (n < nJobs) n <<= 1;
        m_jobs.assign(n, Job{});
        for (auto& j : m_jobs) {
            for (int c = 0; c < 2; ++c) { j.in[c].assign(maxFrames, 0.0f); j.out[c].assign(maxFrames, 0.0f); }
            j.midi.resize(1024); j.bytes.resize(maxBytes);
            j.midiOut.resize(1024); j.outBytes.resize(maxBytes);
        }
        m_carry.resize(maxBytes); m_carryEv.resize(1024);
        m_maxFrames = maxFrames;
        reset();
    }
    void setLatency(uint32_t frames) { m_latency = frames; }
    uint32_t latency() const { return m_latency; }
    uint32_t maxFrames() const { return m_maxFrames; }
    // how long read() may wait for a late engine before it plays silence
    void setMaxWait(std::chrono::microseconds w) { m_maxWait = w; }

    void start(ProcessFn fn, ThreadInitFn init) {
        stop();
        reset();
        m_fn = std::move(fn);
        m_stop = false;
        m_thr = std::thread([this, init] {
            if (init) init();
            engineLoop();
        });
    }
    void stop() {
        if (!m_thr.joinable()) return;
        { std::lock_guard<std::mutex> l(m_mx); m_stop = true; }
        m_cv.notify_all();
        m_thr.join();
    }
    bool running() const { return m_thr.joinable(); }

    // ---- host audio thread ----
    // The next free job (nullptr: the ring is full - the engine is far behind; use carryMidi for the events).
    Job* beginJob(uint32_t frames) {
        const uint64_t h = m_head.load(std::memory_order_relaxed);
        // ring full: these frames are never rendered - they stay in the stream as a gap in front of the next job, so
        // the read side meets them at their place (as silence, or as the frames a debt skips)
        if (h - m_tail >= m_jobs.size()) { m_pendingGap += frames; return nullptr; }
        Job& j = m_jobs[size_t(h & (m_jobs.size() - 1))];
        j.frames = std::min(frames, m_maxFrames); j.nMidi = 0; j.nBytes = 0; j.nMidiOut = 0; j.nOutBytes = 0; j.hasInput = false;
        j.gap = m_pendingGap; m_pendingGap = 0;
        // events of jobs that could not be queued go first, at frame 0
        for (uint32_t k = 0; k < m_nCarryEv; ++k) addMidi(j, 0, m_carry.data() + m_carryEv[k].off, m_carryEv[k].len);
        m_nCarryEv = 0; m_nCarry = 0;
        return &j;
    }
    bool addMidi(Job& j, uint32_t pos, const uint8_t* d, uint32_t len) {
        if (j.nMidi >= j.midi.size() || j.nBytes + len > j.bytes.size()) return false;
        j.midi[j.nMidi++] = { std::min(pos, j.frames ? j.frames - 1 : 0u), len, j.nBytes };
        std::memcpy(j.bytes.data() + j.nBytes, d, len); j.nBytes += len;
        return true;
    }
    void setInput(Job& j, const float* l, const float* r) {
        std::memcpy(j.in[0].data(), l, sizeof(float) * j.frames);
        std::memcpy(j.in[1].data(), r ? r : l, sizeof(float) * j.frames);
        j.hasInput = true;
    }
    void carryMidi(const uint8_t* d, uint32_t len) {
        if (m_nCarryEv >= m_carryEv.size() || m_nCarry + len > m_carry.size()) { ++m_droppedEvents; return; }
        m_carryEv[m_nCarryEv++] = { 0, len, m_nCarry };
        std::memcpy(m_carry.data() + m_nCarry, d, len); m_nCarry += len;
    }
    // The engine's "going to sleep" and our "a job is there" are a store followed by a load on each side; with
    // acquire/release alone both loads may miss the other store (StoreLoad reordering, x64 and arm64) and the engine
    // would sleep its 5 ms timeout - so both handshakes are seq_cst.
    void submit() {
        m_head.fetch_add(1, std::memory_order_seq_cst);
        if (m_engineIdle.load(std::memory_order_seq_cst)) { std::lock_guard<std::mutex> l(m_mx); m_cv.notify_one(); }
    }
    // n frames of output (latency frames behind what was submitted). MIDI OUT of the frames read is handed to
    // midiOut(data, len, posInThisRead). Returns the frames that came from the engine (the rest is silence).
    template <class MidiOutFn>
    uint32_t read(float* l, float* r, uint32_t n, MidiOutFn&& midiOut) {
        uint32_t got = 0, fromEngine = 0;
        while (got < n) {
            if (m_silence > 0) {   // the latency (start / after a reset)
                const uint32_t k = uint32_t(std::min<uint64_t>(m_silence, n - got));
                std::fill(l + got, l + got + k, 0.0f); if (r) std::fill(r + got, r + got + k, 0.0f);
                got += k; m_silence -= k; continue;
            }
            const bool queued = m_tail != m_head.load(std::memory_order_relaxed);
            Job& j = m_jobs[size_t(m_tail & (m_jobs.size() - 1))];
            if (queued && m_gapPos < j.gap) {    // the never-queued frames in front of this job: a debt takes them first
                uint64_t g = j.gap - m_gapPos;
                const uint64_t d = std::min(m_debt, g); m_debt -= d; m_gapPos += d; g -= d;
                if (g) {
                    const uint32_t k = uint32_t(std::min<uint64_t>(g, n - got));
                    std::fill(l + got, l + got + k, 0.0f); if (r) std::fill(r + got, r + got + k, 0.0f);
                    got += k; m_gapPos += k; m_underrun += k;
                }
                continue;
            }
            // the engine is late. Already behind (debt): no waiting - it would only take time from the catching up
            if (!queued || (m_tail == m_done.load(std::memory_order_acquire) && (m_debt > 0 || !waitDone()))) {
                const uint32_t k = n - got;
                std::fill(l + got, l + got + k, 0.0f); if (r) std::fill(r + got, r + got + k, 0.0f);
                m_debt += k; m_underrun += k; got = n; break;
            }
            // MIDI OUT of this job's frames [m_readPos, end) - all of it is delivered, skipped frames or not
            uint32_t avail = j.frames - m_readPos;
            uint32_t skip = uint32_t(std::min<uint64_t>(m_debt, avail));   // catching up after an underrun
            uint32_t take = std::min(avail - skip, n - got);
            const uint32_t from = m_readPos, to = m_readPos + skip + take;
            for (uint32_t k = 0; k < j.nMidiOut; ++k) {
                const MidiEv& e = j.midiOut[k];
                if (e.pos < from || e.pos >= to) continue;
                const uint32_t p = e.pos < from + skip ? got : got + (e.pos - from - skip);
                midiOut(j.outBytes.data() + e.off, e.len, std::min(p, n - 1));
            }
            m_debt -= skip;
            std::memcpy(l + got, j.out[0].data() + from + skip, sizeof(float) * take);
            if (r) std::memcpy(r + got, j.out[1].data() + from + skip, sizeof(float) * take);
            got += take; fromEngine += take; m_readPos = to;
            if (m_readPos >= j.frames) { m_readPos = 0; m_gapPos = 0; ++m_tail; }
        }
        return fromEngine;
    }

    uint64_t underrunFrames() const { return m_underrun; }
    uint64_t droppedEvents() const { return m_droppedEvents; }
    double   maxJobMs() const { return m_maxJobMs.load(std::memory_order_relaxed); }
    double   lastJobMs() const { return m_lastJobMs.load(std::memory_order_relaxed); }
    void     resetStats() { m_maxJobMs.store(0.0); m_underrun = 0; }

private:
    void reset() {
        m_head = 0; m_done = 0; m_tail = 0; m_readPos = 0; m_debt = 0; m_pendingGap = 0; m_gapPos = 0; m_silence = m_latency;
        m_nCarry = 0; m_nCarryEv = 0;
    }
    // A short spin (the job is usually about to finish), then a sleep the engine ends when it finishes a job - a
    // busy wait here takes the core (or the SMT sibling) the engine needs.
    bool waitDone() {
        const uint64_t t = m_tail;
        if (m_head.load(std::memory_order_relaxed) == t) return false;   // nothing submitted to wait for
        const auto until = std::chrono::steady_clock::now() + m_maxWait;
        for (int i = 0; i < 256; ++i) {
            if (m_done.load(std::memory_order_acquire) != t) return true;
            MS2K_PIPE_RELAX();
        }
        std::unique_lock<std::mutex> lk(m_doneMx);
        m_hostWaiting.store(true, std::memory_order_seq_cst);
        const bool ok = m_doneCv.wait_until(lk, until, [&] { return m_done.load(std::memory_order_seq_cst) != t; });
        m_hostWaiting.store(false, std::memory_order_relaxed);
        return ok;
    }
    void engineLoop() {
        using clk = std::chrono::steady_clock;
        uint64_t e = 0;
        for (;;) {
            if (e != m_head.load(std::memory_order_acquire)) {
                Job& j = m_jobs[size_t(e & (m_jobs.size() - 1))];
                const auto t0 = clk::now();
                m_fn(j);
                const double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
                m_lastJobMs.store(ms, std::memory_order_relaxed);
                if (ms > m_maxJobMs.load(std::memory_order_relaxed)) m_maxJobMs.store(ms, std::memory_order_relaxed);
                m_done.store(++e, std::memory_order_seq_cst);
                if (m_hostWaiting.load(std::memory_order_seq_cst)) { std::lock_guard<std::mutex> l(m_doneMx); m_doneCv.notify_one(); }
                continue;
            }
            // idle: spin briefly (the next block is usually right behind), then sleep until submit() wakes us
            bool got = false;
            for (int i = 0; i < 2000 && !got; ++i) { MS2K_PIPE_RELAX(); got = m_head.load(std::memory_order_acquire) != e; }
            if (got) continue;
            std::unique_lock<std::mutex> lk(m_mx);
            if (m_stop) break;
            m_engineIdle.store(true, std::memory_order_seq_cst);
            m_cv.wait_for(lk, std::chrono::milliseconds(5), [&] { return m_stop || m_head.load(std::memory_order_seq_cst) != e; });
            m_engineIdle.store(false, std::memory_order_release);
            if (m_stop) break;
        }
    }

    std::vector<Job> m_jobs;
    uint32_t m_maxFrames = 0, m_latency = 0;
    std::chrono::microseconds m_maxWait{ 2000 };
    ProcessFn m_fn;
    std::thread m_thr;
    std::mutex m_mx; std::condition_variable m_cv;
    bool m_stop = false;
    std::atomic<bool> m_engineIdle{ false };
    std::mutex m_doneMx; std::condition_variable m_doneCv;   // the host waiting for a late job
    std::atomic<bool> m_hostWaiting{ false };
    std::atomic<uint64_t> m_head{ 0 }, m_done{ 0 };
    // consumer-only state
    uint64_t m_tail = 0, m_debt = 0, m_pendingGap = 0, m_gapPos = 0, m_silence = 0, m_underrun = 0, m_droppedEvents = 0;
    uint32_t m_readPos = 0;
    std::vector<uint8_t> m_carry; std::vector<MidiEv> m_carryEv; uint32_t m_nCarry = 0, m_nCarryEv = 0;
    std::atomic<double> m_maxJobMs{ 0.0 }, m_lastJobMs{ 0.0 };
};

} // namespace MS2000
