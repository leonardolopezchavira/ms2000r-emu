// PERF-ASYNC bench (2026-10-23): drives the machine as a plugin host does - fixed blocks (default 128 frames at
// 48 kHz) with a scripted performance (program changes, 4-note chords, mod wheel sweeps) - and measures the time of
// every block on the "audio thread". Modes:
//   sync          render() on the calling thread (the plugin as it was)
//   async <L>     Ms2kBlockPipeline: the machine on an engine thread, L frames of latency
// The output (48 kHz float L/R) is written raw to <out.f32> so two runs can be compared bit for bit (after the
// latency shift). Run from the folder with the ROMs:
//   block_bench <sync|async> <latency frames> <seconds> <block> <out.f32> [realtime 0/1]
#include "core/ms2000_runner.h"
#include "core/h8s2350_emulator.h"
#include "core/ms2000_block_pipeline.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <string>
#include <vector>

using clk = std::chrono::steady_clock;

struct Ev { uint64_t frame; uint8_t len; uint8_t d[3]; };

static std::vector<Ev> script(double seconds)
{
    std::vector<Ev> v;
    auto at = [&](double t, uint8_t a, uint8_t b, uint8_t c, uint8_t len = 3) {
        if (t < seconds) v.push_back({ uint64_t(t * 48000.0), len, { a, b, c } });
    };
    const uint8_t chord[4] = { 0x3C, 0x40, 0x43, 0x48 };
    int prog = 0;
    for (double t = 4.0; t + 2.0 < seconds; t += 2.0, ++prog) {
        at(t, 0xC0, uint8_t(prog % 16), 0, 2);                                  // program change
        for (int k = 0; k < 4; ++k) at(t + 0.3 + 0.01 * k, 0x90, uint8_t(chord[k] + (prog % 5)), 0x64);
        for (int s = 0; s <= 20; ++s) at(t + 0.4 + s * 0.05, 0xB0, 0x01, uint8_t(s * 6));   // mod wheel
        for (int k = 0; k < 4; ++k) at(t + 1.6, 0x80, uint8_t(chord[k] + (prog % 5)), 0x00);
        at(t + 1.7, 0xB0, 0x01, 0x00);
    }
    std::sort(v.begin(), v.end(), [](const Ev& a, const Ev& b) { return a.frame < b.frame; });
    return v;
}

int main(int argc, char** argv)
{
    if (argc < 6) { std::printf("block_bench <sync|async> <latency> <seconds> <block> <out.f32> [rt]\n"); return 2; }
    const bool async = std::strcmp(argv[1], "async") == 0;
    const uint32_t latency = uint32_t(std::atoi(argv[2]));
    const double seconds = std::atof(argv[3]);
    const uint32_t N = uint32_t(std::atoi(argv[4]));
    const char* outPath = argv[5];

    setenv("MS2K_MODEL", "R", 0);
    MS2000::Ms2kConfig cfg;
    cfg.romPath = "flash.bin"; cfg.cpuCyclesPerTick = 20000; cfg.sampleRate = 48000; cfg.quietBoot = true;
    cfg.audio.enabled = false; cfg.flashStateSave = false; cfg.flashStateLoad = false;
    MS2000::Ms2kGuiHooks hooks; hooks.logFn = [](const char*) {};
    MS2000::Ms2kRunner runner(cfg, hooks);
    if (!runner.init() || !runner.startManual()) { std::printf("machine did not start\n"); return 3; }

    const auto evs = script(seconds);
    const uint64_t total = uint64_t(seconds * 48000.0);
    std::vector<float> outAll; outAll.reserve(size_t(total) * 2);
    std::vector<double> blockMs; blockMs.reserve(size_t(total / N) + 1);
    std::vector<float> L(N), R(N);
    size_t ei = 0;

    // the machine side of a block: exactly what the plugin's render path does with it
    std::vector<MS2000::Ms2kRunner::MidiEv> mev; mev.reserve(256);
    auto renderBlock = [&](MS2000::Ms2kBlockPipeline::Job& j) {
        mev.clear();
        for (uint32_t k = 0; k < j.nMidi; ++k) {
            const auto& e = j.midi[k];
            MS2000::Ms2kRunner::MidiEv m{}; m.frame = e.pos; m.len = uint8_t(e.len);
            std::memcpy(m.data, j.bytes.data() + e.off, e.len); mev.push_back(m);
        }
        runner.render(j.out[0].data(), j.out[1].data(), j.frames, mev.data(), mev.size());
        j.nMidiOut = 0;
    };

    MS2000::Ms2kBlockPipeline pipe;
    if (async) {
        pipe.prepare(N, 32, 4096);
        pipe.setLatency(latency);
        if (!(argc > 6 && std::atoi(argv[6]) != 0)) pipe.setMaxWait(std::chrono::seconds(10));   // unpaced: a correctness run
        pipe.start([&](MS2000::Ms2kBlockPipeline::Job& j) { renderBlock(j); }, nullptr);
    }

    uint64_t done = 0, underrunAtBoot = ~0ull;
    const auto w0 = clk::now();
    const bool realtime = argc > 6 && std::atoi(argv[6]) != 0;   // pace the blocks like a sound card
    auto next = clk::now();
    while (done < total) {
        const uint32_t n = uint32_t(std::min<uint64_t>(N, total - done));
        const auto t0 = clk::now();
        if (async) {
            MS2000::Ms2kBlockPipeline::Job* j = pipe.beginJob(n);
            if (j) {
                while (ei < evs.size() && evs[ei].frame < done + n) {
                    pipe.addMidi(*j, uint32_t(evs[ei].frame - done), evs[ei].d, evs[ei].len); ++ei;
                }
                pipe.submit();
            }
            pipe.read(L.data(), R.data(), n, [](const uint8_t*, uint32_t, uint32_t) {});
        } else {
            mev.clear();
            while (ei < evs.size() && evs[ei].frame < done + n) {
                MS2000::Ms2kRunner::MidiEv m{}; m.frame = uint32_t(evs[ei].frame - done); m.len = evs[ei].len;
                std::memcpy(m.data, evs[ei].d, evs[ei].len); mev.push_back(m); ++ei;
            }
            runner.render(L.data(), R.data(), n, mev.data(), mev.size());
        }
        const auto t1 = clk::now();
        blockMs.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        if (blockMs.back() > 8.0 && std::getenv("BENCH_SPIKES"))
            std::printf("[SPIKE] t=%.3f %.1f ms mono %.6f-%.6f\n", double(done) / 48000.0, blockMs.back(),
                        std::chrono::duration<double>(t0.time_since_epoch()).count(), std::chrono::duration<double>(t1.time_since_epoch()).count());
        for (uint32_t k = 0; k < n; ++k) { outAll.push_back(L[k]); outAll.push_back(R[k]); }
        done += n;
        if (async && done >= 4u * 48000u && underrunAtBoot == ~0ull) underrunAtBoot = pipe.underrunFrames();
        if (async && std::getenv("BENCH_URLOG")) {
            static uint64_t lastU = 0; const uint64_t u = pipe.underrunFrames();
            if (u != lastU) { std::printf("[UR] t=%.3f +%llu\n", double(done) / 48000.0, (unsigned long long)(u - lastU)); lastU = u; }
        }
        if (realtime) {   // a sound card: the next callback one period later - a late one is not made up for in a burst
            next += std::chrono::nanoseconds(uint64_t(n) * 1000000000ull / 48000ull);
            const auto now = clk::now();
            if (now > next) next = now; else std::this_thread::sleep_until(next);
        }
    }
    const double wall = std::chrono::duration<double>(clk::now() - w0).count();
    if (async) pipe.stop();

    // stats after the boot (t > 4 s)
    const double deadline = double(N) / 48.0;
    std::vector<double> s(blockMs.begin() + std::min(blockMs.size(), size_t(4.0 * 48000.0 / N)), blockMs.end());
    std::vector<double> sorted = s; std::sort(sorted.begin(), sorted.end());
    double sum = 0; for (double x : s) sum += x;
    size_t over = 0, over70 = 0; for (double x : s) { if (x > deadline) ++over; if (x > 0.7 * deadline) ++over70; }
    auto pct = [&](double p) { return sorted.empty() ? 0.0 : sorted[std::min(sorted.size() - 1, size_t(p * double(sorted.size())))]; };
    std::printf("[BENCH] mode=%s latency=%u block=%u: %zu blocks after boot, deadline %.3f ms\n", argv[1], latency, N, s.size(), deadline);
    std::printf("[BENCH] audio-thread ms per block: mean %.3f  p50 %.3f  p99 %.3f  p99.9 %.3f  max %.3f\n",
                sum / double(s.size()), pct(0.5), pct(0.99), pct(0.999), sorted.empty() ? 0.0 : sorted.back());
    std::printf("[BENCH] blocks over deadline: %zu, over 70%%: %zu; mean load %.1f %%; wall %.2f s for %.1f s\n",
                over, over70, 100.0 * sum / double(s.size()) / deadline, wall, seconds);
    if (async) std::printf("[BENCH] pipeline: underrun frames %llu (after the boot: %llu), max engine ms per job %.3f\n",
                           (unsigned long long)pipe.underrunFrames(), (unsigned long long)(pipe.underrunFrames() - (underrunAtBoot == ~0ull ? 0 : underrunAtBoot)), pipe.maxJobMs());
    if (FILE* f = std::fopen(outPath, "wb")) { std::fwrite(outAll.data(), 4, outAll.size(), f); std::fclose(f); }
    if (FILE* f = std::fopen((std::string(outPath) + ".ms").c_str(), "wb")) { for (double x : blockMs) std::fprintf(f, "%.4f\n", x); std::fclose(f); }
    runner.stop();
    return 0;
}
