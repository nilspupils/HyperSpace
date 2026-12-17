# HyperSpace Reverb — Fachliche Referenzen

The algorithm in DSP_ALGORITHM.md is an original engineering proposal derived from general DSP principles. It is not a reproduction of any commercial product. Verify formulas with unit tests and use these resources as background, not as code to indiscriminately copy.

## Feedback Delay Networks
- Sebastian J. Schlecht, Emanuel A. P. Habets: *On Lossless Feedback Delay Networks* (2016 preprint), https://arxiv.org/abs/1606.07729 — lossless feedback matrix analysis. Orthogonal Givens layers are a sufficient construction for the proposed fixed-delay lossless network.
- Julius O. Smith III: *Physical Audio Signal Processing*, https://www.dsprelated.com/freebooks/pasp/ — digital waveguides, allpass filters, delay networks, waveguide meshes.
- Vesa Välimäki, Julian D. Parker, Lauri Savioja, Julius O. Smith, Jonathan S. Abel: *Fifty Years of Artificial Reverberation* (IEEE Transactions on Audio, Speech, and Language Processing, 2012) — overview of algorithmic reverberation.

## Numerical acoustics and geometry
- Stefan Bilbao: *Numerical Sound Synthesis: Finite Difference Schemes and Simulation in Musical Acoustics* (Wiley, 2009). Physical PDE/FDTD background; optional mesh research.
- Weyl asymptotics for a nondispersive d-dimensional continuum: leading mode count N(f) approximately V_d*pi^(d/2)/Gamma(1+d/2)*(f/c)^d for rectangular/regular domains at high frequencies. Density proportional to f^(d−1), not a direct prediction for the 16-delay FDN or dispersive plate.
- Huygens principle: distinguish free-space Green functions in odd/even spatial dimensions, including interior tails in 2D and 4D. Physical model only, not a claim that the proposed FDN simulates such tails.

## Plugin build
- JUCE repository and build requirements: https://github.com/juce-framework/JUCE
- JUCE CMake API: https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md
- Steinberg VST3 SDK: https://github.com/steinbergmedia/vst3sdk
- pluginval: https://github.com/Tracktion/pluginval

Select and pin JUCE and optional validation tools according to actual dependencies. Read applicable licenses before redistribution. No assertion of current platform support or specific SDK versions is made in this brief.
