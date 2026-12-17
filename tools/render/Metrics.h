#pragma once
// Offline impulse-response metrics (TEST_PLAN.md §C). Pure C++, no external dependencies.
// All levels are absolute (no per-IR normalisation before energy calculations).

#include <ostream>
#include <string>
#include <vector>

namespace hyperspace::metrics {

struct DecayFit {
    bool available = false;
    double rt60 = 0.0;        // extrapolated to 60 dB [s]
    double r2 = 0.0;          // coefficient of determination of the linear dB fit
    double startDb = 0.0;     // fit range on the Schroeder curve [dB]
    double endDb = 0.0;
    double tStart = 0.0;      // time of fit range [s]
    double tEnd = 0.0;
    std::string reason;       // why unavailable ("" if available)
};

struct BandDecay {
    double centerHz = 0.0;
    double energyDb = 0.0;    // band energy (FFT, octave), absolute dB re 1.0^2 * s
    DecayFit t20;
};

struct EchoDensityPoint {
    double t = 0.0;           // window centre [s]
    double ned = 0.0;         // normalised echo density (1 = Gaussian)
};

struct IrMetrics {
    double sampleRate = 0.0;
    double duration = 0.0;
    double peak[2] = {0, 0};
    double rms[2] = {0, 0};
    double energy[2] = {0, 0};           // sum x^2 / fs  [s * FS^2]
    double arrivalTime = 0.0;            // first |x| > peak * 1e-3 (-60 dB re peak) [s]
    double lastAboveMinus120 = 0.0;      // last sample above -120 dBFS [s]
    double spectralCentroidHz = 0.0;
    DecayFit edt, t20, t30;
    std::vector<BandDecay> bands;        // 250 Hz, 1 kHz, 4 kHz
    double echoWindowMs = 30.0;
    double mixingTime = -1.0;            // first window centre with NED >= 0.9 [s], -1 = never
    std::vector<EchoDensityPoint> echoDensity;
    double lateWindowStart = 0.1, lateWindowEnd = 1.1;
    double lateCorrelation = 0.0;        // wet-only interchannel correlation in late window
    double sideToMidDb = 0.0;            // late-window side/mid energy ratio
};

/// left/right: stereo IR. The decay analysis uses the energy average of both channels.
IrMetrics analyze(const std::vector<float>& left, const std::vector<float>& right, double sampleRate);

/// Schroeder fit on an energy-decay curve given in dB (0 dB at t=0).
DecayFit fitDecay(const std::vector<double>& edcDb, double sampleRate, double startDb, double endDb, double multiplier);

/// Schroeder backward integration of squared samples, in dB re total energy.
std::vector<double> schroederDb(const std::vector<double>& energyPerSample);

void writeJson(std::ostream& os, const IrMetrics& m, int indent);

} // namespace hyperspace::metrics
