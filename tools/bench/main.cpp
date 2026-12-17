// hyperspace_bench — release DSP benchmark (TEST_PLAN.md §D). Times process() only;
// no file I/O or allocation inside the timed region. Usage: hyperspace_bench [--json FILE] [--seconds S]

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "hyperspace/HyperSpaceReverb.h"

#ifndef HYPERSPACE_BUILD_ID
#define HYPERSPACE_BUILD_ID "unknown"
#endif

using namespace hyperspace;

struct Result {
    std::string config;
    double fs;
    int block;
    double meanUs, p95Us, maxUs, rtf;
    long long retunes;
};

int main(int argc, char** argv)
{
    std::string jsonPath;
    double seconds = 20.0;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--json") && i + 1 < argc) jsonPath = argv[++i];
        else if (!std::strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = std::atof(argv[++i]);
        else { std::fprintf(stderr, "usage: hyperspace_bench [--json FILE] [--seconds S]\n"); return 2; }
    }
    std::vector<Result> results;
    const char* configs[] = {"default", "d4_maxdispersion_automation", "dual_engine_crossfade_worstcase"};
    for (double fs : {48000.0, 96000.0})
        for (int block : {64, 256})
            for (int c = 0; c < 3; ++c) {
                HyperSpaceReverb rv;
                Parameters p;
                if (c >= 1) { p.dimension = 4; p.dispersion = 100; p.wMotion = 50; p.diffusion = 100; p.decay = 10; }
                rv.setParameters(p);
                rv.prepare({fs, static_cast<unsigned>(block)});
                std::vector<float> in(static_cast<std::size_t>(block)), l(in.size()), r(in.size());
                unsigned s = 1;
                for (auto& v : in) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; v = 0.1f * (static_cast<float>(s) / 4294967295.0f - 0.5f); }
                const long long blocks = static_cast<long long>(seconds * fs / block);
                const long long warm = static_cast<long long>(fs / block); // 1 s warm-up
                std::vector<double> times;
                times.reserve(static_cast<std::size_t>(blocks));
                for (long long b = 0; b < warm + blocks; ++b) {
                    if (c == 1) { p.damping = static_cast<float>((b * 7) % 100); p.dimension = 3.0f + static_cast<float>(b % 100) / 100.0f; rv.setParameters(p); }
                    if (c == 2) {
                        // a new size whenever the previous retune has finished -> crossfade nearly all the time
                        if (rv.diagnostics().transition == HyperSpaceReverb::Transition::none) { p.size = p.size > 50 ? 20.0f : 80.0f; }
                        rv.setParameters(p);
                    }
                    const auto t0 = std::chrono::steady_clock::now();
                    rv.process(in.data(), in.data(), l.data(), r.data(), static_cast<unsigned>(block));
                    const auto t1 = std::chrono::steady_clock::now();
                    if (b >= warm) times.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
                }
                double sum = 0;
                for (double t : times) sum += t;
                std::vector<double> sorted = times;
                std::sort(sorted.begin(), sorted.end());
                Result res;
                res.config = configs[c];
                res.fs = fs;
                res.block = block;
                res.meanUs = sum / static_cast<double>(times.size());
                res.p95Us = sorted[static_cast<std::size_t>(0.95 * static_cast<double>(sorted.size() - 1))];
                res.maxUs = sorted.back();
                res.rtf = (sum * 1e-6) / (static_cast<double>(blocks) * block / fs);
                res.retunes = static_cast<long long>(rv.diagnostics().retunes);
                results.push_back(res);
                std::printf("%-34s fs=%6.0f block=%4d mean=%8.2f us p95=%8.2f us max=%8.2f us RTF=%.4f retunes=%lld\n",
                            res.config.c_str(), fs, block, res.meanUs, res.p95Us, res.maxUs, res.rtf, res.retunes);
            }
    std::size_t memBytes = 0; // delay memory of both engines at 48 kHz (maximum size/wSize)
    for (int v : maxLineLengths(48000.0)) memBytes += 2 * static_cast<std::size_t>(v) * sizeof(float);
    std::printf("delay memory (2 engines) at 48 kHz: %.2f MB\n", static_cast<double>(memBytes) / 1e6);
    if (!jsonPath.empty()) {
        std::ofstream js(jsonPath);
        js << "{\n  \"build\": \"" << HYPERSPACE_BUILD_ID << "\",\n  \"seconds_per_case\": " << seconds
           << ",\n  \"delay_memory_bytes_48k\": " << memBytes << ",\n  \"results\": [\n";
        for (std::size_t i = 0; i < results.size(); ++i) {
            const auto& r = results[i];
            js << "    {\"config\": \"" << r.config << "\", \"fs\": " << r.fs << ", \"block\": " << r.block
               << ", \"mean_us\": " << r.meanUs << ", \"p95_us\": " << r.p95Us << ", \"max_us\": " << r.maxUs
               << ", \"rtf\": " << r.rtf << ", \"retunes\": " << r.retunes << "}" << (i + 1 < results.size() ? "," : "") << "\n";
        }
        js << "  ]\n}\n";
    }
    return 0;
}
