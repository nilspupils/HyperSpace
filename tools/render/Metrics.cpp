#include "Metrics.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <iomanip>

namespace hyperspace::metrics {
namespace {

constexpr double kPi = 3.14159265358979323846;

void fft(std::vector<std::complex<double>>& a)
{
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * kPi / static_cast<double>(len);
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (std::size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0);
            for (std::size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

/// RBJ constant-0-dB-peak band-pass, Q = sqrt(2) (~1 octave). Processed in double.
std::vector<double> bandpass(const std::vector<double>& x, double fc, double fs)
{
    const double w0 = 2.0 * kPi * fc / fs, q = std::sqrt(2.0);
    const double alpha = std::sin(w0) / (2.0 * q), cw = std::cos(w0);
    const double a0 = 1.0 + alpha;
    const double b0 = alpha / a0, b2 = -alpha / a0, a1 = -2.0 * cw / a0, a2 = (1.0 - alpha) / a0;
    std::vector<double> y(x.size());
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (std::size_t n = 0; n < x.size(); ++n) {
        const double v = b0 * x[n] + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x[n]; y2 = y1; y1 = v;
        y[n] = v;
    }
    return y;
}

} // namespace

std::vector<double> schroederDb(const std::vector<double>& e)
{
    std::vector<double> edc(e.size());
    double acc = 0.0;
    for (std::size_t i = e.size(); i-- > 0;) {
        acc += e[i];
        edc[i] = acc;
    }
    const double total = edc.empty() ? 0.0 : edc[0];
    for (auto& v : edc) v = (total > 0.0 && v > 0.0) ? 10.0 * std::log10(v / total) : -400.0;
    return edc;
}

DecayFit fitDecay(const std::vector<double>& edcDb, double fs, double startDb, double endDb, double multiplier)
{
    DecayFit f;
    f.startDb = startDb;
    f.endDb = endDb;
    std::size_t i1 = edcDb.size(), i2 = edcDb.size();
    for (std::size_t i = 0; i < edcDb.size(); ++i)
        if (edcDb[i] <= startDb) { i1 = i; break; }
    for (std::size_t i = i1; i < edcDb.size(); ++i)
        if (edcDb[i] <= endDb) { i2 = i; break; }
    if (i1 >= edcDb.size() || i2 >= edcDb.size() || i2 <= i1 + 2) {
        f.reason = i1 < edcDb.size() && i2 < edcDb.size() ? "fit range < 3 samples (direct sound dominates)" : "insufficient dynamic range";
        return f;
    }
    f.tStart = static_cast<double>(i1) / fs;
    f.tEnd = static_cast<double>(i2) / fs;
    // least squares y = a + b t
    double st = 0, sy = 0, stt = 0, sty = 0;
    const double n = static_cast<double>(i2 - i1 + 1);
    for (std::size_t i = i1; i <= i2; ++i) {
        const double t = static_cast<double>(i) / fs, y = edcDb[i];
        st += t; sy += y; stt += t * t; sty += t * y;
    }
    const double den = n * stt - st * st;
    if (den <= 0.0) { f.reason = "degenerate fit"; return f; }
    const double b = (n * sty - st * sy) / den;
    const double a = (sy - b * st) / n;
    double ssr = 0, sst = 0;
    const double mean = sy / n;
    for (std::size_t i = i1; i <= i2; ++i) {
        const double t = static_cast<double>(i) / fs, y = edcDb[i];
        ssr += (y - (a + b * t)) * (y - (a + b * t));
        sst += (y - mean) * (y - mean);
    }
    if (b >= 0.0) { f.reason = "non-decaying"; return f; }
    f.r2 = sst > 0.0 ? 1.0 - ssr / sst : 0.0;
    f.rt60 = -60.0 / b;
    (void)multiplier; // the multiplier is implicit in -60/slope (EDT x6, T20 x3, T30 x2)
    // Truncation bias: require the remaining tail after the fit end to cover >= RT/2.
    const double remaining = static_cast<double>(edcDb.size()) / fs - f.tEnd;
    if (remaining < 0.5 * f.rt60) {
        f.reason = "truncated tail (render longer)";
        return f;
    }
    f.available = true;
    return f;
}

IrMetrics analyze(const std::vector<float>& left, const std::vector<float>& right, double fs)
{
    IrMetrics m;
    m.sampleRate = fs;
    const std::size_t N = std::min(left.size(), right.size());
    m.duration = static_cast<double>(N) / fs;
    const std::vector<float>* ch[2] = {&left, &right};
    double peakAll = 0.0;
    for (int c = 0; c < 2; ++c) {
        double pk = 0, e = 0;
        for (std::size_t i = 0; i < N; ++i) {
            const double v = (*ch[c])[i];
            pk = std::max(pk, std::fabs(v));
            e += v * v;
        }
        m.peak[c] = pk;
        m.energy[c] = e / fs;
        m.rms[c] = N ? std::sqrt(e / static_cast<double>(N)) : 0.0;
        peakAll = std::max(peakAll, pk);
    }
    m.arrivalTime = -1.0;
    for (std::size_t i = 0; i < N; ++i)
        if (std::max(std::fabs(left[i]), std::fabs(right[i])) > peakAll * 1e-3) {
            m.arrivalTime = static_cast<double>(i) / fs;
            break;
        }
    const double floorLin = std::pow(10.0, -120.0 / 20.0);
    for (std::size_t i = N; i-- > 0;)
        if (std::max(std::fabs(left[i]), std::fabs(right[i])) > floorLin) {
            m.lastAboveMinus120 = static_cast<double>(i + 1) / fs;
            break;
        }

    // Broadband decay: energy average of both channels.
    std::vector<double> e(N);
    for (std::size_t i = 0; i < N; ++i)
        e[i] = 0.5 * (static_cast<double>(left[i]) * left[i] + static_cast<double>(right[i]) * right[i]);
    const auto edc = schroederDb(e);
    m.edt = fitDecay(edc, fs, 0.0, -10.0, 6.0);
    m.t20 = fitDecay(edc, fs, -5.0, -25.0, 3.0);
    m.t30 = fitDecay(edc, fs, -5.0, -35.0, 2.0);

    // Spectrum (first 2^20 samples max) for centroid and octave band energies.
    std::size_t nfft = 1;
    while (nfft < N && nfft < (1u << 20)) nfft <<= 1;
    std::vector<double> power(nfft / 2 + 1, 0.0);
    for (int c = 0; c < 2; ++c) {
        std::vector<std::complex<double>> buf(nfft);
        for (std::size_t i = 0; i < std::min(N, nfft); ++i) buf[i] = (*ch[c])[i];
        fft(buf);
        for (std::size_t k = 0; k <= nfft / 2; ++k) power[k] += std::norm(buf[k]);
    }
    double num = 0, den = 0;
    for (std::size_t k = 1; k <= nfft / 2; ++k) {
        const double f = static_cast<double>(k) * fs / static_cast<double>(nfft);
        num += f * power[k];
        den += power[k];
    }
    m.spectralCentroidHz = den > 0 ? num / den : 0.0;

    const double centers[3] = {250.0, 1000.0, 4000.0};
    for (double fc : centers) {
        BandDecay b;
        b.centerHz = fc;
        double be = 0.0;
        for (std::size_t k = 1; k <= nfft / 2; ++k) {
            const double f = static_cast<double>(k) * fs / static_cast<double>(nfft);
            if (f >= fc / std::sqrt(2.0) && f < fc * std::sqrt(2.0)) be += power[k];
        }
        // Parseval: sum|X|^2 / nfft = sum x^2; average over the two channels; divide by fs
        be = be / static_cast<double>(nfft) * 2.0 / 2.0 / fs;
        b.energyDb = be > 0 ? 10.0 * std::log10(be) : -400.0;
        std::vector<double> xl(N), xr(N);
        for (std::size_t i = 0; i < N; ++i) { xl[i] = left[i]; xr[i] = right[i]; }
        const auto yl = bandpass(xl, fc, fs), yr = bandpass(xr, fc, fs);
        std::vector<double> eb(N);
        for (std::size_t i = 0; i < N; ++i) eb[i] = 0.5 * (yl[i] * yl[i] + yr[i] * yr[i]);
        b.t20 = fitDecay(schroederDb(eb), fs, -5.0, -25.0, 3.0);
        m.bands.push_back(b);
    }

    // Normalised echo density (Abel & Huang): rectangular 30 ms window, hop 10 ms, left channel,
    // fraction of samples with |h| > local RMS divided by erfc(1/sqrt 2) = 0.3173.
    const std::size_t win = static_cast<std::size_t>(std::lround(m.echoWindowMs * 1e-3 * fs));
    const std::size_t hop = static_cast<std::size_t>(std::lround(0.010 * fs));
    for (std::size_t start = 0; start + win <= N && hop > 0; start += hop) {
        double ss = 0.0;
        for (std::size_t i = start; i < start + win; ++i) ss += static_cast<double>(left[i]) * left[i];
        if (ss <= 0.0) continue; // all-zero window excluded
        const double sigma = std::sqrt(ss / static_cast<double>(win));
        std::size_t cnt = 0;
        for (std::size_t i = start; i < start + win; ++i)
            if (std::fabs(left[i]) > sigma) ++cnt;
        EchoDensityPoint p;
        p.t = (static_cast<double>(start) + 0.5 * static_cast<double>(win)) / fs;
        p.ned = static_cast<double>(cnt) / static_cast<double>(win) / 0.3173105078629141;
        if (m.mixingTime < 0.0 && p.ned >= 0.9) m.mixingTime = p.t;
        if (p.t <= 3.0) m.echoDensity.push_back(p);
    }

    // Late-window stereo statistics.
    m.lateWindowEnd = std::min(m.lateWindowEnd, m.duration);
    const auto i0 = static_cast<std::size_t>(m.lateWindowStart * fs), i1 = static_cast<std::size_t>(m.lateWindowEnd * fs);
    double sll = 0, srr = 0, slr = 0;
    for (std::size_t i = i0; i < i1 && i < N; ++i) {
        sll += static_cast<double>(left[i]) * left[i];
        srr += static_cast<double>(right[i]) * right[i];
        slr += static_cast<double>(left[i]) * right[i];
    }
    m.lateCorrelation = (sll > 0 && srr > 0) ? slr / std::sqrt(sll * srr) : 0.0;
    const double mid = 0.5 * (sll + srr + 2 * slr), side = 0.5 * (sll + srr - 2 * slr);
    m.sideToMidDb = (mid > 0 && side > 0) ? 10.0 * std::log10(side / mid) : -400.0;
    return m;
}

namespace {
void fitJson(std::ostream& os, const char* name, const DecayFit& f, const std::string& pad)
{
    os << pad << "\"" << name << "\": {\"available\": " << (f.available ? "true" : "false")
       << ", \"rt60_s\": " << f.rt60 << ", \"r2\": " << f.r2 << ", \"range_db\": [" << f.startDb << ", "
       << f.endDb << "], \"range_s\": [" << f.tStart << ", " << f.tEnd << "], \"reason\": \"" << f.reason << "\"}";
}
} // namespace

void writeJson(std::ostream& os, const IrMetrics& m, int indent)
{
    const std::string p(static_cast<std::size_t>(indent), ' ');
    os << std::setprecision(6);
    os << "{\n";
    os << p << "  \"sample_rate_hz\": " << m.sampleRate << ",\n";
    os << p << "  \"duration_s\": " << m.duration << ",\n";
    os << p << "  \"peak\": [" << m.peak[0] << ", " << m.peak[1] << "],\n";
    os << p << "  \"rms\": [" << m.rms[0] << ", " << m.rms[1] << "],\n";
    os << p << "  \"energy\": [" << m.energy[0] << ", " << m.energy[1] << "],\n";
    os << p << "  \"energy_units\": \"sum(x^2)/fs\",\n";
    os << p << "  \"arrival_time_s\": " << m.arrivalTime << ",\n";
    os << p << "  \"last_above_minus120dbfs_s\": " << m.lastAboveMinus120 << ",\n";
    os << p << "  \"spectral_centroid_hz\": " << m.spectralCentroidHz << ",\n";
    os << p << "  \"schroeder_channels\": \"energy average L/R\",\n";
    fitJson(os, "edt", m.edt, p + "  "); os << ",\n";
    fitJson(os, "t20", m.t20, p + "  "); os << ",\n";
    fitJson(os, "t30", m.t30, p + "  "); os << ",\n";
    os << p << "  \"bands\": [\n";
    for (std::size_t i = 0; i < m.bands.size(); ++i) {
        os << p << "    {\"center_hz\": " << m.bands[i].centerHz << ", \"energy_db\": " << m.bands[i].energyDb << ",\n";
        fitJson(os, "t20", m.bands[i].t20, p + "     ");
        os << "}" << (i + 1 < m.bands.size() ? "," : "") << "\n";
    }
    os << p << "  ],\n";
    os << p << "  \"echo_density\": {\"window_ms\": " << m.echoWindowMs
       << ", \"hop_ms\": 10, \"channel\": \"left\", \"mixing_time_ned090_s\": " << m.mixingTime << ", \"profile\": [";
    for (std::size_t i = 0; i < m.echoDensity.size(); ++i)
        os << (i ? ", " : "") << "[" << m.echoDensity[i].t << ", " << m.echoDensity[i].ned << "]";
    os << "]},\n";
    os << p << "  \"late_window_s\": [" << m.lateWindowStart << ", " << m.lateWindowEnd << "],\n";
    os << p << "  \"late_interchannel_correlation\": " << m.lateCorrelation << ",\n";
    os << p << "  \"late_side_to_mid_db\": " << m.sideToMidDb << "\n";
    os << p << "}";
}

} // namespace hyperspace::metrics
