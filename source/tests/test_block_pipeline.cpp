// PERF-ASYNC-1: Ms2kBlockPipeline unit test - a fake engine that writes a running frame counter as audio and echoes
// every MIDI IN event as MIDI OUT at the same frame. Checked for host block sizes that vary per call and latencies
// that are not a multiple of them: every output sample and every MIDI OUT event must come out exactly `latency`
// frames after it went in.
#include <cstdlib>
#include "core/ms2000_block_pipeline.h"
#include <cstdio>
#include <cstdint>
#include <thread>
#include <vector>

using MS2000::Ms2kBlockPipeline;

static int run(uint32_t maxBlock, uint32_t latency, uint32_t seed)
{
    Ms2kBlockPipeline pipe;
    pipe.prepare(maxBlock, 16, 1024);
    pipe.setLatency(latency);
    pipe.setMaxWait(std::chrono::seconds(5));
    uint64_t engineFrame = 0;
    pipe.start([&](Ms2kBlockPipeline::Job& j) {
        for (uint32_t k = 0; k < j.frames; ++k) { j.out[0][k] = float(engineFrame + k); j.out[1][k] = -float(engineFrame + k); }
        for (uint32_t k = 0; k < j.nMidi; ++k) j.addMidiOut(j.midi[k].pos, j.bytes.data() + j.midi[k].off, j.midi[k].len);
        engineFrame += j.frames;
    }, nullptr);

    uint32_t lcg = seed;
    auto rnd = [&] { lcg = lcg * 1664525u + 1013904223u; return lcg >> 8; };
    uint64_t hostFrame = 0, nextEvent = 37;
    std::vector<uint64_t> sentAt, gotAt;
    std::vector<float> L(maxBlock * 3), R(maxBlock * 3);
    int bad = 0;
    for (int b = 0; b < 4000; ++b) {
        const uint32_t n = 1 + rnd() % (maxBlock * 3);              // longer than maxBlock too: split into jobs
        for (uint32_t off = 0; off < n; ) {
            const uint32_t m = std::min(maxBlock, n - off);
            auto* j = pipe.beginJob(m);
            if (!j) { std::printf("ring full\n"); return 1; }
            while (nextEvent < hostFrame + off + m) {
                const uint8_t d[3] = { 0x90, uint8_t(sentAt.size() & 0x7F), 0x40 };
                pipe.addMidi(*j, uint32_t(nextEvent - hostFrame - off), d, 3);
                sentAt.push_back(nextEvent);
                nextEvent += 1 + rnd() % 300;
            }
            pipe.submit();
            off += m;
        }
        const uint32_t got = pipe.read(L.data(), R.data(), n, [&](const uint8_t* d, uint32_t len, uint32_t pos) {
            if (len != 3 || d[0] != 0x90 || d[1] != uint8_t(gotAt.size() & 0x7F)) ++bad;
            gotAt.push_back(hostFrame + pos);
        });
        (void)got;
        for (uint32_t k = 0; k < n; ++k) {
            const uint64_t f = hostFrame + k;
            const float want = f < latency ? 0.0f : float(f - latency);
            if (L[k] != want || R[k] != -want) { if (bad < 5) std::printf("sample %llu: %f want %f\n", (unsigned long long)f, L[k], want); ++bad; }
        }
        hostFrame += n;
    }
    pipe.stop();
    size_t checked = 0;
    for (size_t i = 0; i < gotAt.size(); ++i, ++checked)
        if (gotAt[i] != sentAt[i] + latency) { if (bad < 10) std::printf("event %zu at %llu want %llu\n", i, (unsigned long long)gotAt[i], (unsigned long long)(sentAt[i] + latency)); ++bad; }
    std::printf("maxBlock %u latency %u: %llu frames, %zu events out of %zu sent (the rest are inside the latency at the end), underruns %llu, errors %d\n",
                maxBlock, latency, (unsigned long long)hostFrame, checked, sentAt.size(), (unsigned long long)pipe.underrunFrames(), bad);
    return bad || pipe.underrunFrames() ? 1 : 0;
}


// Recovery: the engine stalls 20 ms now and then (a page fault, a preemption); the host is paced like a sound card and
// waits at most 0.5 ms. After each stall the output must be the exact latency-shifted stream again.
static int runStalls()
{
    Ms2kBlockPipeline pipe;
    const uint32_t N = 128, latency = 256;
    pipe.prepare(N, 8, 1024);                                     // a small ring: the stall overflows it (lost blocks)
    pipe.setLatency(latency);
    pipe.setMaxWait(std::chrono::microseconds(500));
    uint64_t jobs = 0, engineFrame = 0;
    pipe.start([&](Ms2kBlockPipeline::Job& j) {
        if (++jobs % 400 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        for (uint32_t k = 0; k < j.frames; ++k) { j.out[0][k] = float(engineFrame + k); j.out[1][k] = 0.0f; }
        engineFrame += j.frames;
    }, nullptr);
    std::vector<float> L(N), R(N);
    uint64_t hostFrame = 0, submitted = 0; int bad = 0, okBlocks = 0, badBlocks = 0;
    auto next = std::chrono::steady_clock::now();
    float lastShift = 0.0f;
    for (int b = 0; b < 2000; ++b) {
        if (auto* j = pipe.beginJob(N)) { pipe.submit(); submitted += N; }
        pipe.read(L.data(), R.data(), N, [](const uint8_t*, uint32_t, uint32_t) {});
        // the engine's frame counter counts rendered frames; lost (never queued) blocks shift it - what must hold is
        // that inside a block the stream is continuous and the shift is the one since the last recovery
        bool cont = true;
        for (uint32_t k = 1; k < N; ++k) if (L[k] != 0.0f && L[k] != L[k - 1] + 1.0f) cont = false;
        if (L[N - 1] != 0.0f) { const float shift = float(hostFrame + N - 1) - L[N - 1]; if (cont) { ++okBlocks; lastShift = shift; } else ++badBlocks; }
        hostFrame += N;
        next += std::chrono::microseconds(2667);
        std::this_thread::sleep_until(next);
    }
    pipe.stop();
    // the last block played after the last stall: the delay host -> stream must be latency + the frames lost to the ring
    const uint64_t lost = hostFrame - submitted;
    if (lastShift != float(latency + lost)) { std::printf("final shift %.0f, want %llu (latency %u + lost %llu)\n", lastShift, (unsigned long long)(latency + lost), latency, (unsigned long long)lost); ++bad; }
    std::printf("stalls: %d continuous blocks, %d with a cut (a stall), underrun frames %llu, lost frames %llu, final delay %.0f\n",
                okBlocks, badBlocks, (unsigned long long)pipe.underrunFrames(), (unsigned long long)lost, lastShift);
    // CI-1 (2026-12-19): the count of continuous blocks depends on the scheduler. A shared CI virtual machine is not
    // real-time, so it can set a lower minimum with MS2K_TEST_MIN_OK_BLOCKS. The checks of the stream stay the same.
    int minOk = 1800;
    if (const char* e = std::getenv("MS2K_TEST_MIN_OK_BLOCKS"); e && *e) minOk = std::atoi(e);
    return bad || pipe.underrunFrames() == 0 || okBlocks < minOk ? 1 : 0;
}

int main()
{
    int fails = 0;
    fails += run(128, 256, 1);
    fails += run(128, 128, 2);
    fails += run(64, 300, 3);
    fails += run(512, 512, 4);
    fails += run(100, 1, 5);
    fails += runStalls();
    std::printf(fails ? "FAILED\n" : "OK\n");
    return fails ? 1 : 0;
}
