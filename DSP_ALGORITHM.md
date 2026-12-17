# HyperSpace Reverb — DSP-Algorithmus (normativ)

## 1. Architektur

```text
L/R -> sanitize -> PreDelay -> Input Diffusor -> Input Projection B
                                                     |
                                                     v
                  +----------------------------------+-------------+
                  |     16 Delay Lines, one state per vertex       |
                  |       read -> dispersive AP -> loop loss       |
                  |                      |                         |
                  |                      v                         |
                  |        orthogonal axis mixing A(D)             |
                  |                      |                         |
                  +--------- input + feedback -> write ------------+
                                     |
             taps (after AP, before loss) -> stereo projection C(D,w)
                                     |
                     width -> wet gain -> dry/wet -> output trim
```

All lines must be read before any is written for a sample. The output taps do not feed a second unintended feedback loop. Dry path is delay-free; wet pre-delay is intentional effect timing, not plugin latency. Mono is promoted to equal L/R amplitude; maintain unity dry gain per output channel for mono input. No hidden hard clipping.

## 2. Hypercube FDN and continuous dimensionality

Use 16 vertices indexed 0..15; bit 0 is X, bit 1 Y, bit 2 Z, bit 3 W. A line is attached to each vertex, not each edge. At D=1, only vertices 0 and 1 are reachable from the input; at D=2, vertices 0..3; at D=3, 0..7; at D=4 all 16. These are topological reachability statements for zero initial state and static parameters.

The four edge layers are disjoint pairwise orthogonal Givens rotations:
- gX=1, gY=clamp(D−1,0,1), gZ=clamp(D−2,0,1), gW=clamp(D−3,0,1).
- For each axis k=0..3, theta[k]=(pi/4)*g[k].
- For every i with bit k unset, j=i XOR (1<<k).
- u and v are the two values before either is overwritten.
- (u',v') = (cos(theta)*u + sin(theta)*v, −sin(theta)*u + cos(theta)*v).
- Apply layers X,Y,Z,W in that order. At g=0 the layer is exactly identity; at g=1 each pair mixes at 45 degrees.

```cpp
// Pseudocode. Cache coefficients; use exact 1/0 at disabled axes.
void mixAxes(std::array<float, 16>& a, const Coeffs& c) noexcept {
    for (unsigned k = 0; k < 4; ++k)
        for (unsigned i = 0; i < 16; ++i)
            if ((i & (1u << k)) == 0) {
                unsigned j = i ^ (1u << k);
                float u = a[i], v = a[j];
                a[i] = c.cos[k]*u + c.sin[k]*v;
                a[j] = -c.sin[k]*u + c.cos[k]*v;
            }
}
```

A(D)=Rw Rz Ry Rx. A^T A=I for every D, including intermediate values. Do not interpolate two arbitrary matrix coefficient sets: that generally loses orthogonality. Smooth D per sample and calculate or update angle coefficients at sample-time-based control intervals (no block-size dependence); if interpolating angles or sin/cos, re-normalize the coefficient pair. In static lossless mode rotations + integer delays preserve energy. Time-varying rotation remains sample-wise norm preserving when coefficient pairs remain normalized.

This structured orthogonal matrix is the V1 requirement, rather than a single dense Householder matrix. It gives exact axis isolation and gradual activation of subspaces. No guarantee that the number of acoustically significant resonances follows the continuum Weyl law; measure the response.

## 3. Delay layout and size control

Deterministic nonuniform base delays in milliseconds, indexed by vertex (start values):
`[23.3, 31.7, 37.1, 41.9, 47.3, 53.1, 59.9, 67.7, 73.1, 79.9, 83.3, 89.9, 97.1, 101.3, 109.7, 113.9]`.

- q=size/100; global scale s=0.25*pow(16,q) (0.25 to 4, midpoint 1).
- W scale sw=0.5*pow(4,wSize/100), applied only to vertices with bit 3 set.
- Mi=max(1, round(baseMs[i]*s*(bit3?sw:1)*fs/1000)).
- Optionally choose nearby distinct odd/coprime lengths deterministically (within ±1% or 3 samples, whichever larger); document actual lengths. The reverberation is not dependent on exact primality.
- Preallocate for maximum lengths (4*2*113.9 ms plus safety samples). Memory scales linearly with fs and line count; log measured allocation.

For static delays use integer ring buffers. Live size/wSize control: two fully preallocated independent engines, with their own filter/delay states. Update the inactive engine to desired lengths, clear it without large one-shot audio-thread operations, then crossfade complete wet outputs over at least 250 ms (linear convex weights). No feedback between engines. Coalesce pending updates and start the next retune only after current transition ends. Use bounded incremental clearing or generation-tagged storage; avoid data races and reallocations. Document temporary tail reduction during resizing and validate click-free output. At reset/prepare set both lengths deterministically. Keep audio/control processing of the two engines sample-aligned. For D≤3 and unchanged size a wSize change must NOT reset/crossfade the reachable wet network. A later D>3 uses the latest wSize; implement pending application safely.

No internal delay modulation in V1: focus on W output motion, avoid pitch modulation and time-varying fractional-delay feedback energy problems. Optional later modulation needs explicit stability/artefact tests. Shared pre-delay is feedforward only; for changes crossfade old/new integer buffer taps (zero samples = direct wet feed), smoothly and without allocations.

## 4. Input and output projections

For stereo input use energy-normalized M/S transform m=(L+R)/sqrt(2), s=(L−R)/sqrt(2); inject into vertex 0 and vertex 1 respectively with fixed injection gain (initial 0.35, calibrate). Mono input uses L=R and s=0. All other B rows exactly zero. Diffuse the two signals with their own input allpass chains before injection.

Read both active vertex taps, with higher-axis weights gradually increasing:
- w_i = product of g_k for all set bits k in i (empty product 1).
- For moving W readout only, multiply weights for bit3=1 by 1+0.5*wMotion/100*sin(phase); never modulate the feedback matrix or lengths with wMotion. LFO phase accumulates per sample; initial rate 0.13 Hz, continuous.
- Normalize by sqrt(sum of squared weights). For stereo M/S output use cM[i]=w_i/norm and cS[i]=w_i*(-1)^bit0/norm; they are orthogonal because bit0 pairs have equal weights.
- wetM=dot(cM,taps), wetS=dot(cS,taps), stereo L=(wetM+width/100*wetS)/sqrt(2), R=(wetM−width/100*wetS)/sqrt(2).
- With mono signal, both outputs should become active via X coupling over time; assess decorrelation. No clipping as a substitute for gain staging.
- Adjust fixed wet trim against impulse/noise measurements; document calibration; no input-dependent AGC inside FDN.
- Mix equal-power: dry=cos(pi/2*mix/100), wet=sin(pi/2*mix/100); endpoints exact. Correlated dry/wet may sum above unity; provide headroom/output trim rather than claiming peak unity.

When D shrinks, previously reachable states may remain isolated and decay. Projection suppresses them gradually; do not abruptly reset tail. No guarantee on subjective loudness continuity; measure and optionally apply a bounded, smoothed dimension-dependent *output* gain only if necessary.

## 5. Dispersion (independent of dimension)

Each delay output passes through a series of first-order allpasses, e.g. four stages. Preferred implementation is a normalized lattice, preserving per-sample state energy even when coefficient changes:

```text
b = sqrt(1-a*a)
y = a*x + b*s
s_next = b*x - a*s
H(z) = (a + z^-1) / (1 + a*z^-1)
tau(omega) = (1-a^2)/(1+a^2+2*a*cos(omega))
```

Here s is one delay-state value, not the global size parameter. For |a|<1 frozen coefficient gives unity magnitude. For time-varying a, the 2x2 update still preserves x²+s²=y²+s_next² in exact arithmetic; this is stronger than naive coefficient-modulated direct-form allpass. Smooth coefficients or dispersion input, and keep |a|≤0.95. At dispersion=0 use a=0, i.e. each stage is one sample of pure delay; account for this baseline in loop length.

Suggested static coefficients at 100%: [−0.91,−0.84,−0.68,−0.5]; scale by dispersion/100 and repeatably vary slightly by vertex if desired. Negative a gives greater delay at low frequencies, a useful plate-like dispersion cue. This is not a physical spring/plate model: four first-order stages may not generate sufficient audible dispersion; inspect group delay and rendered impulses. If the effect is too weak, increase stage count under a documented CPU budget or introduce multi-sample allpasses (lattice state implemented as ring buffer, H=(a+z^-m)/(1+a*z^-m)). Keep zero-dispersion baseline accounted for. Sample-rate normalization of shape must be measured and documented; if adding fixed sample lengths, scale them in time. No non-unity gain inside the allpass cascade.

Input diffusion: four standard fixed Schroeder allpasses per M/S with different small delays, e.g. M=[3.1,4.7,7.3,11.1] ms, S=[3.7,5.9,8.9,12.7] ms, |a|≈0.65. Use interpolation between undiffused and diffused signal, d=diffusion/100, (1−d)*input+d*allpassChain(input). Feedforward only; this blend is not itself an allpass. Dimension/dispersion remain independent of diffusion.

## 6. Damping and target decay

For integer line delay Mi and total allpass group delay at reference frequency (initial 1 kHz), use approximate cycle time Ti=(Mi+sum tau(omega_ref))/fs seconds. Target loop gain gi=10^(-3*Ti/RT60). Smoothing decay in log(time) domain is recommended. RT60 is a target, not a guarantee of exact frequency-independent T60 when mixing unequal dispersive lines.

Frequency-dependent damping per line, after AP and before A:
```text
h = damping/100
fc = min(8000*pow(0.15,h), 0.45*fs)
p = exp(-2*pi*fc/fs)
lp = (1-p)*x + p*lp_prev
v = gi * ((1-h)*x + h*lp)
```
At h=0 damping filter bypasses in signal path but scalar loop loss remains. With static h, decay filter has maximum magnitude <= gi < 1 and unity normalized DC before gi. For h>0 high frequencies decay faster. Fixed parameter stability derives from norm-bounded filters and orthogonal feedback, not from clipping. Parameter changes in the one-pole filter, loop loss and delay transitions need empirical stress verification; do not claim a universal proof for arbitrary time-varying parameters. For line AP state, check numerical coefficient normalization.

Process order per sample:
1. Read all ring buffers.
2. Run dispersive lattices per channel and retain taps.
3. Compute loop losses and build vector v.
4. Orthogonally mix v.
5. Write v + B*input into each delay.
6. Project taps; calculate wet L/R, then mix dry.

All state is preallocated; no audio-thread coefficient design requiring unbounded work. Use per-sample smoother or fixed sample-counter control interval (e.g. 16 samples) independent of blocks. Cache expensive coefficients. Denormals: flush-to-zero in host where available plus tiny-state zeroing or equivalent portable mitigation. Add optional diagnostic assertions/non-finite counters in test build. In production, sanitize invalid input and contain invalid state; bounded reset/mute recovery only on actual fault, not normal operation.

## 7. Recommended portable API

```cpp
struct Parameters { /* stable fields from PROJECT_SPEC, physical units */ };
struct PrepareSpec { double sampleRate; unsigned maxBlockSize; };
class HyperSpaceReverb {
public:
    bool prepare(const PrepareSpec&); // allocate/validate; non realtime
    void reset() noexcept;           // lifecycle call; document cost/concurrency
    void setParameters(const Parameters&) noexcept; // audio thread only
    void process(const float* inL, const float* inR,
                 float* outL, float* outR, unsigned n) noexcept;
};
```
Allow in-place buffers with matched channels; read input samples before writing outputs. null inR = mono or explicit bus adapter; document null/output conventions. Plugin wrapper owns thread-safe parameter transport and calls setParameters on audio thread. Core is single-thread-owned after prepare; precondition no concurrent reset/prepare/process. No allocation in process or setParameters.

Recommended units: DelayLine, AllpassLattice, InputDiffusor, LoopDamping, AxisMixer, StereoProjection, ParamSmoother, FdnEngine, HyperSpaceReverb. Unit-test each independently, deterministic test hooks for lossless network and inspection of line activity (not exposed to plugin state or production RT API). Offline render tests compare 1D/2D/3D/4D impulse responses at matched size/decay.

## 8. Separate optional physical model — research, not a dependency

After V1, separately implement an offline or reduced-size D-dimensional waveguide mesh. Each internal node has 2D bidirectional traveling-wave ports. In power-normalized coordinates use weighted Householder scattering S=2vv^T/(v^Tv)−I, v=(sqrt(gX),sqrt(gX),...,sqrt(gW),sqrt(gW)). Inactive ports reflect locally; connect only matching opposing ports via delays. At equal active admittances classical equal-junction mixing is recovered. Reflection/damping at boundaries, source and receiver coordinates are defined explicitly. Initial off-axis states zero. Test total energy at reflecting lossless boundaries. This network is distinct from the 16-delay FDN.

For a separate FDTD version use Cartesian finite differences on p_tt=c² sum_k p_kk, rectangular dimensions and stable CFL bound c*dt*sqrt(sum(1/dx_k²))≤1; specify boundary conditions, source discretization, grid resolution, numerical dispersion. A 4D 16^4 grid is 65,536 spatial points, not necessarily suitable for realtime. Even-dimensional continuum wave equations exhibit interior light-cone tails; do not claim the FDN produces that Green function. Compare offline impulse responses to a standard 3D model before drawing acoustic conclusions. No optional model blocks the mandatory VST3 delivery.
