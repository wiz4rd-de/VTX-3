// Every engine constant of SPEC §7, one named value each, with its provenance tag:
//   (R) manufacturer's printed words or calibration target, (S) schematic, (C) computed from R/S (or "C from
//   D"), (D) decided in the spec. Every (D) constant lives here (SPEC preface); a retuned (D) value is
//   changed here only, with old value, new value and reason in DECISIONS.md "Retuned (D) constants".
// The key -> tone -> bus table (R-E4) and the summer table (R-E6) are in harp_table.h.
#pragma once

#include <cstdint>

namespace vcx3::organ {

// ---------------------------------------------------------------------------------------------------------
// R-E1 Rates, timing, smoothing
constexpr int kOversample = 4;                      // (D) R-E1: voice path at 4 f_s
constexpr double kDecimPassbandMaxHz = 20000.0;     // (D) R-E1: f_pass = min(20 kHz, 0.4535 f_s)
constexpr double kDecimPassbandRatio = 0.4535;      // (D) R-E1
constexpr double kDecimPassbandRippleDb = 0.1;      // (D) R-E1: flat within +-0.1 dB up to f_pass
constexpr double kDecimStopbandDb = 90.0;           // (D) R-E1: >= 90 dB from f_s - f_pass upwards
constexpr int64_t kFrameNum = 13;                   // (D) R-E1/R-E3: frame = 13/5000 s = 2.6 ms
constexpr int64_t kFrameDen = 5000;                 // (D) R-E1/R-E3
constexpr int kFrameBits = 65;                      // (R) R-E3: 65-bit scan frame
constexpr double kScanClockHz = 25000.0;            // (D) R-E3: 65 bits at 25 kHz = 2.6 ms
constexpr double kRampSeconds = 0.005;              // (D) R-E1: knob and drawbar gains ramp linearly in 5 ms
constexpr double kSnapEpsilon = 1e-6;               // (D) R-E1: 1-pole smoothers snap within 1e-6 of target
constexpr double kAntiDenormal = 1e-20;             // (D) R-E14: +1e-20 on even, -1e-20 on odd frames

// ---------------------------------------------------------------------------------------------------------
// R-E2 Tone generator
constexpr double kMasterClockHz = 2000240.0;        // (D) R-E2: master clock at tune 0
constexpr double kTuneRangeCents = 50.0;            // (R) R-E2: TUNE +-50 cents; cents = (v - 64) * 50/64
constexpr int kTuneCentre = 64;                     // §4.2: 64 = 0 cents
constexpr int kNumTones = 97;                       // (R) R-E2: tones t = 0 (C1) .. 96 (C9)
constexpr int kTopOctaveFirstTone = 85;             // (R) R-E2: top octave = tones 85..96 (C#8 .. C9)
constexpr int kTopOctaveDivisors[12] = {            // (D) R-E2: N for C#, D, D#, E, F, F#, G, G#, A, A#, B, C
    451, 426, 402, 379, 358, 338, 319, 301, 284, 268, 253, 239};
constexpr double kTopOctaveDeviationCents[12] = {   // (C) R-E2: deviation from ET (A4 = 440 Hz) at tune 0
    +0.08, -1.19, -0.80, +1.19, -0.12, -0.60, -0.44, +0.11, +0.76, +1.15, +0.87, -0.58};
constexpr int kChainStagesC = 8;                    // (R) R-E2: the C chain divides down to t = 0
constexpr int kChainStagesOther = 7;                // (R) R-E2: the other chains end at t = 1..11
constexpr double kTosDuty = 0.50;                   // (D) R-E2: top-octave duty (TOS_DUTY)
constexpr double kLowestToneHz = 32.70;             // (R) R-E2: harp chart starts at 32.70 Hz
constexpr double kHighestToneHz = 8372.0;           // (R) R-E2: nothing above 8372 Hz
constexpr double kAliasLimitDb = -70.0;             // (D) R-E2: aliases <= -70 dB re fundamental, 20 Hz-20 kHz

// ---------------------------------------------------------------------------------------------------------
// R-E3 Keying
constexpr int kNumKeys = 61;                        // §2: keys 1..61 = MIDI notes 36..96
constexpr int kLowestNote = 36;                     // §2: key k is MIDI note 35 + k
constexpr int kHighestNote = 96;
constexpr int kNumSources = 17;                     // §2: 16 MIDI channels + the computer keyboard
constexpr int kKeyboardSource = 16;                 // source index of the computer keyboard

// ---------------------------------------------------------------------------------------------------------
// R-E4 Harp matrix and buses
constexpr double kBusAmplitudeV = 0.25;             // (D) R-E4: A_S, bus = 0.25 V x sum of keyed tones (linear, D)

// ---------------------------------------------------------------------------------------------------------
// R-E5 Fixed filters (all S). Filter A: bus -39k- a; C1 a-gnd; R1 a-b; R2 b-c; C2 b-out; C3 c-gnd; unity
// follower of c. Filter B (F8): 39k with 560 pF to ground.
constexpr double kFilterRInOhm = 39e3;              // (S) R-E5
constexpr double kFilterR1Ohm = 390e3;              // (S) R-E5
constexpr double kFilterR2Ohm = 390e3;              // (S) R-E5
constexpr double kFilterR2StarOhm = 270e3;          // (S) R-E5: buses marked * in R-E4
constexpr double kFilterBRohm = 39e3;               // (S) R-E5: F8
constexpr double kFilterBCfarad = 560e-12;          // (S) R-E5: F8
constexpr double kFilterBPoleHz = 7287.0;           // (C) R-E5: 1 / (2 pi 39k 560p)
constexpr double kFilterMatchDb = 0.5;              // (D) R-E5: discrete vs analytic within +-0.5 dB

// Fixed filter identifiers (R-E5). F8 is filter B; all others are filter A.
enum class FilterId : uint8_t { F1, F2, F3, F4, F5, F6, F7, F8, F8p, F9, F10 };
constexpr int kNumFilterIds = 11;

struct FilterParts {
  double c1, c2, c3;  // farads
};
// (S) R-E5 table, indexed by FilterId. F8 (filter B) has no C1..C3 and holds zeros here.
constexpr FilterParts kFilterParts[kNumFilterIds] = {
    {0.16e-6, 0.033e-6, 1200e-12},   // F1
    {0.082e-6, 0.022e-6, 680e-12},   // F2
    {0.047e-6, 0.012e-6, 330e-12},   // F3
    {0.022e-6, 6800e-12, 150e-12},   // F4
    {0.01e-6, 3300e-12, 82e-12},     // F5
    {4700e-12, 1500e-12, 39e-12},    // F6
    {2700e-12, 680e-12, 22e-12},     // F7
    {0.0, 0.0, 0.0},                 // F8: filter B, see kFilterBRohm / kFilterBCfarad
    {1200e-12, 390e-12, 10e-12},     // F8'
    {0.01e-6, 1200e-12, 27e-12},     // F9
    {1500e-12, 680e-12, 12e-12},     // F10
};

// ---------------------------------------------------------------------------------------------------------
// R-E6 Footage summers: R_f and C_c per footage are in harp_table.h (kSummers).
// (D) R-E6: the 10 uF output capacitors into the 10 kOhm drawbars (1.6 Hz) are not modelled.

// ---------------------------------------------------------------------------------------------------------
// R-E7 Drawbars, presets, mixer
constexpr double kDrawbarDbPerStep = 3.0;           // (D) R-E7: drawbar law (trim default; range 2.0..4.0)
constexpr double kSelectorTauS = 1e-3;              // (S) R-E7: 100 kOhm x 0.01 uF
constexpr double kMixerFeedbackOhm = 33e3;          // (S) R-E7
constexpr double kMixerInputOhm = 100e3;            // (S) R-E7
constexpr double kMixerGain = 0.33;                 // (S) R-E7: M = -0.33 x sum(gate x mix)
// Preset footage masks (R), bit f = footage f in panel order 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1'.
constexpr uint16_t kPresetI = 0b000000111;          // (R) R-E7: P16 + P5 1/3 + P8
constexpr uint16_t kPresetII = 0b100101101;         // (R) R-E7: P16 + P8 + P4 + P2 + P1
constexpr uint16_t kPresetIII = 0b111111111;        // (R) R-E7: all nine

// ---------------------------------------------------------------------------------------------------------
// R-E8 Percussion (upper manual only)
constexpr double kPercCapF = 22e-6;                 // (S) R-E8
constexpr double kPercFixedOhm = 4.7e3;             // (S) R-E8
constexpr double kPercPotOhm = 500e3;               // (S) R-E8: 500 kOhm A pot
constexpr double kPercPotLawDecades = 2.0;          // (D) R-E8: a = (10^(2x) - 1) / 99, x = PD/127
constexpr double kPercLevelGain = 5.0;              // (D) R-E8: PERC = -0.33 x 5 x (PV/127) x e x S_p (6:1 total)
constexpr double kPercRatioTarget = 6.0;            // (R/D) R-E8: 4' perc + drawbar 4' = 6 x drawbar 4' alone
constexpr double kPercTauAtPd0 = 0.103;             // (C from D) R-E8: tau at PD 0
constexpr double kPercTauAtPd64 = 1.12;             // (C from D) R-E8
constexpr double kPercTauAtPd127 = 11.1;            // (C from D) R-E8

// ---------------------------------------------------------------------------------------------------------
// R-E9 Key click
constexpr double kClickGateSeconds = 0.004;         // (R) R-E9: 4 ms burst
// (D) R-E9: CLICK_AMP_V. RETUNED (precedence rule): 0.15 V -> 0.271 V -> 0.206 V. Reason: AC-E9.1 measures
// the mean peak-to-peak of the first 200 bursts at the output node (KC 127, OD 0, tone flat, rotary off,
// volume 127, 48 kHz) against the (R) target 0.60 V +-0.02 V. With 0.15 V it measured 0.355 V (the old
// overdrive at OD 0 had gain -1.818 and compressed; the decimator's band limit also changes the peak-to-peak);
// 0.271 V, the smallest change that passed (0.580046 V), followed. The overdrive pot law change of 2026-11-30
// (R-E10: OD 0 is linear, gain -2) raised 0.271 V to 0.81197 V; 0.206 V is the smallest change from 0.271 V
// that passes at 0.001 V resolution (KICKOFF / preface): it measures 0.617217 V, 0.207 V measures 0.620213 V.
constexpr double kClickAmpV = 0.206;
constexpr double kClickTargetPpV = 0.60;            // (R target) R-E9: mean p-p of the first 200 bursts
constexpr uint32_t kClickSeed = 0x56435833u;        // (D) R-E14: xorshift32 seed at prepare()

// ---------------------------------------------------------------------------------------------------------
// R-E10 Overdrive and tone control
constexpr double kOdInputOhm = 500e3;               // (S) R-E10: R_i
constexpr double kOdFeedbackOhm = 1e6;              // (S) R-E10
constexpr double kOdPotOhm = 1e6;                   // (S) R-E10: 1 MOhm B pot, a divider Y -> ground; R_p (Y to wiper) = 1 MOhm x (1 - OD/127)
constexpr double kOdDiodeIs = 2.52e-9;              // (D) R-E10: I_s
constexpr double kOdDiodeN = 1.752;                 // (D) R-E10: n
constexpr double kOdThermalV = 25.85e-3;            // (D) R-E10: V_T
constexpr double kRailV = 4.5;                      // (D) R-E10: op-amp swing on the 12 V supply (overdrive and tone-control outputs)
constexpr double kRailKneeV = 1.0;                  // (D) R-E10 v1.4: soft rail, linear up to kRailV - 1 V, reaches kRailV at kRailV + 1 V
constexpr double kToneBassHz = 250.0;               // (D) R-E10: low-shelf midpoint
constexpr double kToneTrebleHz = 3000.0;            // (D) R-E10: high-shelf midpoint
constexpr double kToneRangeDb = 12.0;               // (D) R-E10: gain = 12 dB x clamp((v - 64)/63, -1, 1)

// ---------------------------------------------------------------------------------------------------------
// R-E11 Rotary effect (host rate)
constexpr double kRotTauLowS = 4.84;                // (S/C) R-E11: 220 kOhm x 22 uF
constexpr double kRotTauHighS = 1.0;                // (S/C) R-E11: 100 kOhm x 10 uF
constexpr double kRotFastLowHz = 6.897;             // (R) R-E11: period 145 ms
constexpr double kRotFastHighHz = 7.692;            // (R) R-E11: period 130 ms
constexpr double kRotSlowLowHz = 0.70;              // (D) R-E11: ROT_SLOW_LOW_HZ (trim default)
constexpr double kRotSlowHighHz = 0.83;             // (D) R-E11: ROT_SLOW_HIGH_HZ (trim default)
constexpr int kBbdStages = 512;                     // (S) R-E11: MN3004, d = 256 / f_bbd
constexpr double kRotLowFcHz = 43000.0;             // (D) R-E11: low BBD clock centre
constexpr double kRotLowM = 0.13;                   // (D) R-E11: low sweep
constexpr double kRotHighFcHz = 64000.0;            // (D) R-E11: high BBD clock centre
constexpr double kRotHighM = 0.125;                 // (D) R-E11: high sweep
constexpr double kRotLowPreLpHz = 4867.0;           // (C) R-E11: 180 kOhm x2, 330 pF, 100 pF
constexpr double kRotLowPreLpQ = 0.91;              // (C) R-E11
constexpr double kRotLowPostLpHz = 658.0;           // (C) R-E11: 100 kOhm x2, 3900 pF, 1500 pF
constexpr double kRotLowPostLpQ = 0.81;             // (C) R-E11
constexpr double kRotHighHpHz = 800.0;              // (D) R-E11: 1-pole high-pass of the high path
constexpr double kRotHighPreLpHz = 4867.0;          // (D) R-E11: same as the low path
constexpr double kRotHighPreLpQ = 0.91;             // (D) R-E11
constexpr double kRotHighPostLpHz = 4522.0;         // (C) R-E11: 91 kOhm x2, 680 pF, 220 pF (two cascaded)
constexpr double kRotHighPostLpQ = 0.88;            // (C) R-E11
constexpr double kRotAmDepth = 0.35;                // (D) R-E11: ROT_AM_DEPTH (trim default 35 %)
constexpr double kRotMixDry = 0.5;                  // (D) R-E11: rot = 0.5 in + 0.7 wet_low + 0.7 wet_high
constexpr double kRotMixLow = 0.7;                  // (D) R-E11
constexpr double kRotMixHigh = 0.7;                 // (D) R-E11
constexpr double kRotOnTauS = 1e-3;                 // (D) R-E11: ROTARY ON mix r, 1-pole

// ---------------------------------------------------------------------------------------------------------
// R-E12 Volume and output
constexpr double kOutputPerVolt = 0.25;             // (D) R-E12: engine output = output node x 0.25 per volt (v1.4; was 0.5)
constexpr double kOutputClip = 1.0;                 // (D) R-E12: ceiling +-1.0
constexpr double kOutputKnee = 0.85;                // (D) R-E12 v1.4: soft knee, linear up to 0.85, reaches 1.0 at 1.15
constexpr double kExpressionExponent = 2.0;         // (D) R-E12: (expression/127)^2

// ---------------------------------------------------------------------------------------------------------
// §4.4 Service trims: defaults in steps (see vcx3/params.h for ranges)
constexpr int kTrimSlowLowDefault = 70;             // 0.70 Hz in 0.01 Hz steps
constexpr int kTrimSlowHighDefault = 83;            // 0.83 Hz
constexpr int kTrimDepthDefault = 100;              // 100 %
constexpr int kTrimAmDepthDefault = 35;             // 35 %
constexpr int kTrimDrawbarLawDefault = 30;          // 3.0 dB per step in 0.1 dB steps

}  // namespace vcx3::organ
