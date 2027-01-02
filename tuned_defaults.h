// Tuned defaults for knobs whose names are built at run time (DUR_CS_P_<ph>, LINE_CAV_<n>_*, LIQ_<x>_*, RED_*, ...),
// so tools/apply_params.py cannot write them next to their param() call. param() (params.h) uses a value here
// in place of the call's default; a params file or the environment still overrides it. Written by the knob search
// (ref/opt/ksearch/LOG.md): run1 variant B, adopted by the owner 2026-11-17.
#ifndef PUHUJA_TUNED_DEFAULTS_H_
#define PUHUJA_TUNED_DEFAULTS_H_

#include <map>
#include <string>

inline const std::map<std::string, float>& tunedDefaults() {
  static const std::map<std::string, float> m = {
    {"DUR_CS_P_AE", 1.00064433f},
    {"DUR_CS_P_AO", 1.0003866f},
    {"DUR_CS_P_G", 1.18184772f},
    {"DUR_CS_P_HH", 1.00167526f},
    {"DUR_CS_P_IH", 1.0007732f},
    {"DUR_CS_P_K", 1.0003866f},
    {"DUR_CS_P_OW", 1.00167526f},
    {"DUR_CS_P_OY", 0.999871134f},
    {"DUR_CS_P_UW", 1.00115979f},
    {"DUR_CS_P_Y", 1.00090206f},
    {"DUR_CS_P_ZH", 0.999742268f},
    {"LINE_AG_FRIC", 0.290422281f},
    {"LINE_CAV_0_FL", -0.0621746692f},
    {"LINE_CAV_10_FA", 0.449146883f},
    {"LINE_CAV_10_FL", 0.710911393f},  // force2 (2026-12-06)
    {"LINE_CAV_11_FA", -0.180531219f},
    {"LINE_CAV_11_FL", -0.518664489f},  // fast4 (2026-12-17)
    {"LINE_CAV_11_HA", 0.232067825f},
    {"LINE_CAV_12_FA", -0.380344693f},
    {"LINE_CAV_12_FL", -0.659646676f},
    {"LINE_CAV_12_HA", -0.538837182f},  // fast4 (2026-12-17)
    {"LINE_CAV_13_FA", 0.0792205298f},
    {"LINE_CAV_13_FL", -0.0377516858f},
    {"LINE_CAV_13_HA", -0.201349691f},  // force2 (2026-12-05)
    {"LINE_CAV_14_FA", -0.196082872f},
    {"LINE_CAV_14_FL", -0.0195905548f},
    {"LINE_CAV_14_HL", 0.806874037f},
    {"LINE_CAV_16_FA", -0.147790581f},  // fast4 (2026-12-16)
    {"LINE_CAV_16_FL", -0.776623548f},
    {"LINE_CAV_16_HA", -0.414881408f},
    {"LINE_CAV_1_FL", 0.180880255f},  // force2 (2026-12-05)
    {"LINE_CAV_1_HA", -0.059790057f},
    {"LINE_CAV_2_FL", 1.02946659f},
    {"LINE_CAV_2_HL", -0.272873916f},  // force2 (2026-12-06)
    {"LINE_CAV_3_FA", -0.156912088f},
    {"LINE_CAV_3_FL", -0.626863905f},  // force2 (2026-12-05)
    {"LINE_CAV_3_HA", -0.591023219f},
    {"LINE_CAV_3_HL", -0.117291327f},  // force2 (2026-12-05)
    {"LINE_CAV_4_FA", -0.571055626f},  // force2 (2026-12-06)
    {"LINE_CAV_4_HA", -0.290619361f},
    {"LINE_CAV_6_FA", -0.26779206f},
    {"LINE_CAV_6_FL", -0.469597485f},
    {"LINE_CAV_6_HA", 0.731403018f},
    {"LINE_CAV_6_HL", -0.0430780897f},
    {"LINE_CAV_8_FA", -0.114321181f},
    {"LINE_CAV_8_HA", -0.779129163f},
    {"LINE_CAV_8_HL", 0.127088616f},  // force2 (2026-12-05)
    {"LINE_CAV_9_FA", 0.113635598f},
    {"LINE_CAV_9_FL", 0.473560472f},
    {"LINE_CAV_9_HA", 0.67933342f},  // force2 (2026-12-05)
    {"LINE_ROOM_TONE", 0.008f},  // owner 2026-12-13 (pause floor; was 0.0399166492, force2 2026-12-06)
    {"LIQ_J_APH", 0.929209508f},
    {"LIQ_J_LIPL", 1.0311805f},
    {"LIQ_LC_APH", 0.94325456f},
    {"LIQ_LC_LIPA", 0.913414478f},
    {"LIQ_LC_LIPL", 0.968596991f},
    {"LIQ_L_APH", 1.03787649f},
    {"LIQ_L_LIPA", 0.954337726f},  // force2 (2026-12-06)
    {"LIQ_L_LIPL", 0.87753688f},
    {"LIQ_RC_APH", 0.585995378f},
    {"LIQ_RC_LIPA", 0.944742613f},  // force2 (2026-12-05)
    {"LIQ_RC_LIPL", 1.08955974f},
    {"LIQ_R_LIPL", 1.08803287f},  // fast4 (2026-12-16)
    {"LIQ_W_APH", 0.954823953f},
    {"LIQ_W_LIPA", 1.09931291f},
    {"LIQ_W_LIPL", 0.946931811f},
    {"LIQ_W_ROW", 11.5572805f},
    {"RED_I_N_LAB", 0.647884051f},
    {"RED_I_N_PAL", 0.965984226f},
    {"RED_I_N_VEL", 0.935625222f},
    {"RED_I_P_L", 1.05291677f},
    {"RED_I_P_R", 0.777665295f},  // fast4 (2026-12-16)
    {"RED_I_P_W", 0.541296661f},
    {"RED_S_N_COR", 0.487793949f},
    {"RED_S_N_L", 1.01909375f},
    {"RED_S_N_PAL", 0.377568552f},
    {"RED_S_N_V", 1.1031792f},
    {"RED_S_N_VEL", 0.0897851537f},  // fast4 (2026-12-16)
    {"RED_S_P_COR", 0.286075177f},
    {"RED_S_P_R", 0.105216203f},
    {"RED_S_P_V", 0.523298179f},  // force2 (2026-12-06)
    {"RED_S_P_W", 0.639278357f},  // force2 (2026-12-06)
    {"LINE_GI_PINCH_W_AE@f", 5.0f},  // owner 2026-12-26: "all after were better" ("gas"; male: as before, puhuja.cc)
    {"LINE_KV_PINCH_W_EH@m", 4.0f},  // likewise ("kept"; female: as before)
    {"LINE_GI_X_EY@f", 0.70f},  // owner 2026-12-26: "later is better" (male: LINE_G_X, puhuja.cc)
    {"STRING_BULGE_HZ@f", 2400.0f},  // owner 2026-11-29: "for man and woman: new2" (male 1200, string.cc)
    {"LINE_HF_BW@m", 300.0f},  // owner 2026-12-22, by ear, these three: narrower F2 / F3 (1.7-2.7 kHz about 240 -> 185 Hz)
    {"LINE_HF_FC@m", 8000.0f},
    {"LINE_PIRIFORM_Q@m", 12.0f},
    {"LINE_EN_FIN_HUM_C@m", 0.006f},  // 2027-01-01: final b d g hum to the release ("bag", "tub"; female: off)
    {"RED_FULL@m", 0.5f},  // owner 2026-12-22, by ear: full vowels darker beside r and l
    {"CREAK_END_JIT@f", 0.02f},  // owner 2026-12-25: a tenth of the creak that matched the readings (male 0.01, puhuja.cc)
    {"CREAK_END_SHIM@f", 0.03f},  // likewise (male 0.02)
    {"RED_FULL@f", 0.5f},  // owner 2026-12-23, by ear
    {"STRING_SHEAR@f", 3.5f},  // owner 2026-12-22, by ear: at 5.2 with STRING_CD 0.868 alternate cycles differed (male 5.2, string.cc)
    {"LINE_AO_APH@f", 0.5f},  // 2026-12-29: her ɔ was heard as ʊ and oʊ; 200 unseen words 14.97 -> 13.62 % (+-1.35), ɔ right 114 -> 142 of 207
    {"LINE_FLAP_AC@f", 0.01f},  // 2026-12-29: her tapped d ("loader") was heard as l; 200 unseen words, d right 117 -> 134 of 227
    {"EN_FLAP_D_MS@f", 25.0f},  // with it: her d tap 25 ms (the male's 15)
    {"LINE_K_REL_FRIC@f", 0.08f},  // 2026-12-29: her k was heard as t; 130 unseen words, k before a front vowel right 81 -> 96 of 141 (male 0.286, puhuja.cc)
    {"LINE_G_LIQ_MEDIAL@f", 2.0f},  // 2026-12-29: before l the word-initial recipe made her words worse (+3.08 +- 4.38 %)
    {"LINE_GM_X@f", 0.71f},  // 2026-12-29: her g inside a word before a vowel was heard as d; 200 unseen words, g right 104 -> 124 of 211
    {"LINE_EN_K_OPEN_BURST_A@m", 0.12f},  // 2026-12-30: k before ɑ, aʊ, aɪ (see puhuja.cc)
    {"LINE_EN_K_OPEN_REL_FRIC@f", 0.3f},  // likewise: her k right 134 -> 140 of 150 unseen words
    {"LINE_EN_K_ANT_SET@f", 31.0f},  // 2027-01-01: her oʊ too moves toward a k (see puhuja.cc)
    {"LINE_EN_K_AE_X@f", 0.66f},  // 2026-12-30: her k before æ, and in connected speech before i ɪ e ɛ æ (see puhuja.cc)
    {"LINE_EN_K_AE_SLIT_X@f", 0.7f},
    {"LINE_EN_K_AE_BURST_A@f", 0.12f},
    {"LINE_EN_K_FRONT_X_CS@f", 0.7f},
    {"LINE_EN_K_FRONT_SLIT_X_CS@f", 0.75f},
    {"LINE_EN_K_FRONT_BURST_A_CS@f", 0.2f},
    {"LINE_EN_DW_DEVOICE_CS@f", 0.85f},  // 2026-12-31: d before w, "dwell" (see puhuja.cc)
    {"LINE_EN_DW_DEVOICE_CS@m", 0.2f},
    {"LINE_EN_DW_FRIC_CS@f", 2.0f},
    {"LINE_EN_DW_SLIT_A@m", 0.1f},
    {"LINE_EN_DW_FRIC_CS@m", 4.0f},
    {"LINE_EN_DI_DEVOICE@f", 0.6f},
    {"LINE_EN_DI_REL_RE@f", 8.0f},
    {"LINE_EN_ND_DEVOICE@f", 0.6f},
    {"LINE_EN_ND_DEVOICE_CS@f", 0.0f},
    {"LINE_EN_ND_FRIC@f", 2.0f},
    {"LINE_EN_ND_FRIC_CS@f", 8.0f},
    {"LINE_EN_ND_REL_RE@f", 15.0f},
    {"LINE_EN_ND_VEL_MS@f", 60.0f},
    {"LINE_EN_ND_VEL_MS_CS@f", 22.0f},
    {"LINE_EN_ND_VEL_RAMP_MS@f", 8.0f},
    {"LINE_EN_ND_FIN_RELEASE@f", 1.0f},  // her d at the end of "hand", "friend": let go with a burst, as in "gold"
    // ... his: the nose shut before the release, as hers, but only at the end of a word before a pause.
    {"LINE_EN_ND_FIN_RELEASE@m", 1.0f},
    {"LINE_EN_ND_FIN_PRESS@m", 0.65f},
    {"LINE_EN_ND_FINAL_ONLY@m", 1.0f},
    {"LINE_EN_ND_DEVOICE@m", 0.6f},
    {"LINE_EN_ND_FRIC@m", 2.0f},
    {"LINE_EN_ND_REL_RE@m", 15.0f},
    {"LINE_EN_ND_VEL_MS@m", 60.0f},
    {"LINE_EN_ND_VEL_RAMP_MS@m", 8.0f},
    {"LINE_EN_VB_BURST@f", 5.0f},
    {"LINE_EN_VB_RADIATE@m", 1.0f},
    {"LINE_EN_VB_REL_RE@f", 10.0f},
    {"LINE_EN_VD_BURST@f", 5.0f},
    {"LINE_EN_VD_RADIATE@m", 2.0f},
    {"LINE_EN_VD_REL_RE@f", 10.0f},
    {"LINE_EN_VG_REL_AG@f", 0.1f},
    {"LINE_EN_VG_REL_AG@m", 0.1f},
    {"LINE_EN_VG_X_FRONT@f", 0.7f},
    {"LINE_EN_VG_X_FRONT@m", 0.7f},
    {"LINE_EN_VJ_AC@f", 3.0711f},
    {"LINE_EN_CH_ASP@f", 10.0f},
    {"LINE_EN_CH_AG@f", 0.18f},
    {"LINE_EN_CH_GFC@f", 0.13f},
    {"LINE_EN_CH_HIGH_ASP@f", 3.0f},
    {"LINE_EN_VH_ASP@f", 16.0f},
    {"LINE_EN_VH_HIGH_ASP@f", 3.0f},
    {"LINE_EN_VH_GFC@f", 0.2f},
    {"LINE_EN_VT_REL_FRIC@f", 3.0f},
    {"LINE_EN_VZ_LAG_MS@f", 40.0f},
    {"LINE_EN_VZ_FRIC@f", 8.0f},
    {"LINE_EN_VZ_LATE_FRIC@f", 0.6f},
    {"LINE_EN_CH_ASP@m", 10.0f},
    {"LINE_EN_CH_AG@m", 0.18f},
    {"LINE_EN_CH_GFC@m", 0.13f},
    {"LINE_EN_CH_HIGH_ASP@m", 10.0f},
    {"LINE_EN_VH_ASP@m", 5.0f},
    {"LINE_EN_VH_HIGH_ASP@m", 3.0f},
    {"LINE_EN_VH_AG@m", 0.18f},
    {"LINE_EN_VT_REL_FRIC@m", 3.0f},
    {"LINE_EN_VZ_LAG_MS@m", 40.0f},
    {"LINE_EN_VZ_FRIC@m", 8.0f},
    {"LINE_EN_VZ_LATE_FRIC@m", 0.6f},
    {"LINE_EN_VV_AG@f", 0.16f},
    {"LINE_EN_CR_R_APH@f", 0.25f},  // her English ɹ after k b d g f: a narrower throat (heard as l 28 -> 5 of 130 unseen words)
    {"LINE_EN_RCOLOR_FRONT_AT@f", 0.75f},  // her English ɹ between vowels ("Erica", "very"), heard as l: see puhuja.cc
    {"LINE_EN_R_VV_AC@f", 0.8f},
    {"LINE_EN_V_MED_AG@f", 0.21f},  // her English v inside a word ("heavy"): see puhuja.cc
    {"LINE_EN_AA_R_MIX@f", 0.2f},  // her English ɑ before ɹ ("farm", "barn"), heard as aɪ: see puhuja.cc
    {"LINE_EN_M_SHAPE_MIX@f", 0.9f},  // her English m, heard as n: see puhuja.cc
    {"LINE_EN_Z_AG@f", 0.152f},
    {"LINE_EN_Z_START_AG@f", 0.145f},
    {"LINE_DE_Z@f", 0.0f},
    {"LINE_EN_Z_ONE_AG@f", 0.17f},
    {"LINE_EN_Z_ONE_AG@m", 0.13f},
    {"LINE_AE_APH@m", 1.3f},  // 2026-12-29: his æ was heard as a; with LINE_AE_DXC, 200 unseen words -0.97 +- 1.03 points, æ right 156 -> 167 of 201
    {"LINE_AE_DXC@m", 0.05f},  // (the female gains from neither)
    {"LINE_EN_K_START_BURST_A_CS@m", 0.12f},
    {"LINE_EN_K_LINK_ASP@f", 80.0f},
    {"LINE_EN_K_WORD_ASP_CS@f", 4.0f},
    {"LINE_EN_B_LINK_RADIATE@m", 1.0f},
    {"LINE_EN_B_LINK_REL_AG@f", 0.1f},
    {"LINE_EN_G_LINK_REL_AG@f", 0.12f},
    {"LINE_EN_TH_OUT_FRIC", 0.4f},
    {"LINE_EN_TH_OUT_X", 0.92f},
    {"LINE_EN_TH_LINK_ASP@m", 8.0f},
    {"LINE_EN_TH_LINK_FRIC", 0.4f},
    {"LINE_EN_TH_LINK_X", 0.92f},
    {"LINE_EN_JH_LINK_RADIATE@m", 1.0f},
    {"LINE_EN_F_LINK_AB_LEAD_MS@f", 30.0f},
    {"LINE_EN_F_LINK_ASP@f", 20.0f},
    {"LINE_EN_Z_LINK_LAG_MS@f", 40.0f},
    {"LINE_EN_Z_LINK_FRIC@f", 8.0f},
    {"LINE_EN_Z_LINK_LATE_FRIC@f", 0.6f},
    {"LINE_EN_NG_LINK_X", 0.7f},
    {"LINE_EN_NG_LINK_PRE_X", 0.78f},
    {"LINE_EN_K_INIT_BURST_MS@m", 28.0f},
    {"LINE_EN_K_BACK_BURST_A_START@f", 0.12f},  // her first word of a sentence: k right 25 -> 28 of 32
    {"LINE_EN_KW_SLIT_MS@m", 25.0f},  // his k before w, heard t: right 19 -> 37 of 59 unseen words, at the start of a sentence 4 -> 15 of 16
    {"LINE_EN_KW_ASP@m", 0.4f},
    {"LINE_EN_KW_REL_AC@f", 0.5f},  // hers: 35 -> 43 of 59
    {"LINE_EN_K_FRONT_X@m", 0.68f},  // his k before i ɪ eɪ in a word alone, heard p: right 23 -> 31 of 39 unseen words
    {"LINE_EN_K_FRONT_SLIT_X@m", 0.74f},
    {"LINE_EN_K_FRONT_BURST_A@m", 0.15f},
    {"LINE_EN_VL_K_ASP@m", 0.15f},
    {"LINE_EN_VL_K_REL_FRIC@m", 0.3f},
    {"LINE_EN_VL_K_JET_D@m", 0.4f},
    {"LINE_EN_K_OUT_MS", 20.0f},
    {"LINE_EN_K_OUT_X@f", 0.52f},
    {"LINE_EN_G_OUT_MS", 20.0f},
    {"LINE_EN_G_OUT_A@m", 0.12f},
    {"LINE_EN_G_OUT_PRE", 1.0f},
    {"LINE_EN_JH_OUT_RADIATE@m", 1.0f},
    {"LINE_EN_JH_OUT_X@m", 0.72f},
    {"LINE_EN_JH_OUT_X@f", 0.69f},
    {"LINE_EN_K_LINK_ASP@m", 40.0f},
    {"LINE_EN_K_WORD_ASP_CS@m", 8.0f},
    {"LINE_EN_K_WORD_BURST_A_CS@f", 0.12f},
    {"LINE_EN_JH_WORD_AG@m", 0.15f},
    {"LINE_EN_JH_WORD_FLEN@m", 0.8f},
    {"LINE_EN_JH_WORD_HISS@m", 10.0f},
    {"LINE_EN_JI_TO@f", 1.15f},
    {"LINE_EN_N_WORD_X@f", 0.87f},
    {"LINE_EN_PL_START@m", 1.0f},
    {"LINE_EN_PL_START_POP_ONLY@f", 20.0f},
    {"LINE_EN_DH_PAUSE_AC@m", 0.7f},
    {"LINE_EN_DH_PAUSE_AC@f", 0.2f},
    {"LINE_EN_PV_START@m", 1.0f},
    {"LINE_EN_PV_START@f", 1.0f},
    {"LINE_EN_PV_START_POP@f", 20.0f},
    {"LINE_EN_K_LIQ_START_VOT@m", 2.0f},
    {"LINE_GI_X_BACK@f", 0.60f},  // 2026-12-30: with the next two, her word-initial g on unseen words: after "say" 8 -> 16 of 16, after a sentence 12 -> 15
    {"LINE_GI_START_BURST_A@f", 0.12f},
    {"LINE_GI_START_DEVOICE@f", 1.0f},  // (the male gains from none of them)
    {"LINE_AA_MIX_A@f", 0.45f},  // 2026-12-29: her ɑ was heard as ɔ; 200 unseen words 12.00 -> 10.48 % (+-0.86), ɑ right 112 -> 147 of 209 (male 0.197, puhuja.cc)
    {"DUR_CS_FUNC@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"DUR_CS_H@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"EN_ACC_WORD_LEN@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"EN_LONG_WORD_LEN@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"EN_UNACC_CONS_LEN@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"EN_UNACC_WORD_LEN@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"EN_IH_LEN@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"EN_PRE_FINAL_T_VOWEL@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"TRANS_G_W@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"TRANS_V_W@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"TRANS_PAUSE_REL_W@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"LINE_ANTICIP_M_SCALE@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"LINE_ANTICIP_N_SCALE@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"LINE_EH_W@f", 2.0f},  // owner 2026-12-12 (the November w2noff, "all improvements")
    {"LINE_SCHWA_W@f", 1.0f},  // VOWDICT agent36 #2: female only, the pre-search value
    {"LINE_TR_D_PRESS@f", 1.0f},  // ONSET agent36 #1: female word-initial dɹ, CL agent20's fricated alveolar slit
    {"LINE_TR_D_SLIT_X@f", 0.83f},
    {"LINE_TR_D_FRIC@f", 3.0f},
    {"BREATH_PUNCT", 0.288651755f},  // run8
    {"LINE_CAV_0_FA", 0.151704322f},  // run8
    {"LIQ_R_APH", 0.636369874f},  // run11
    {"RED_S_N_LAB", 0.0901215531f},  // run122
    {"LIQ_R_LIPA", 0.954439896f},  // run65
    {"RED_I_N_L", 0.89461715f},  // run60
    {"LINE_CAV_13_HL", 0.528984304f},  // force2 (2026-12-06)
    {"LINE_CAV_12_HL", -0.308003347f},  // run8
    {"LINE_CAV_14_HA", -0.0242015352f},  // run8
    {"LINE_CAV_1_HL", 0.342704501f},  // run8
    {"LINE_CAV_8_FL", -0.180381297f},  // force2 (2026-12-05)
    {"LIQ_J_LIPA", 1.09865454f},  // run8
    {"LIQ_W_MIX", 0.479652937f},  // run8
    {"LINE_CAV_0_HA", 0.467348081f},  // run7
    {"LINE_CAV_10_HA", 0.677442958f},  // run7
    {"LINE_CAV_10_HL", 0.0901175663f},  // run7
    {"LINE_CAV_11_HL", 0.0301453561f},  // run7
    {"LINE_CAV_1_FA", -0.303965732f},  // run7
    {"LINE_CAV_2_HA", -0.721089974f},  // run7
    {"LINE_CAV_4_FL", -0.80047455f},  // run7
    {"LINE_CAV_9_HL", -0.124499895f},  // run7
    {"LINE_CAV_2_FA", 0.578061413f},  // force1 (2026-12-04)
    {"RED_S_P_L", 0.27746949f},  // force1 (2026-12-04)
    {"EN_ACC_PITCH_AT_F", 0.596875246f},  // force1 (2026-12-04)
    {"LINE_GAIN", 9.56078433e-06f},  // force1 (2026-12-04)
    {"LINE_CAV_0_HL", 0.638179798f},  // force1 (2026-12-04)
    {"LINE_CAV_16_HL", -1.04545102f},  // force1 (2026-12-04)
    {"EN_ACC_DIP_ST_F", 5.54938957f},  // force1 (2026-12-04)
    {"LINE_CAV_4_HL", -0.143411762f},  // force1 (2026-12-04)
    {"RED_S_N_W", 0.150000006f},  // fast5 (2026-12-17)
    // English o in the one throat (2027-01-01), fitted on words with o and sentences with "go"; his and, by LINE_EN_VQF_3_*, her offsets
    {"LINE_EN_V3_XC", 0.386885f},
    {"LINE_EN_V3_AC", 1.51091f},
    {"LINE_EN_V3_WC", 2.63628f},
    {"LINE_EN_V3_ALIP", 1.66876f},
    {"LINE_EN_V3_APH", 1.3405f},
    {"LINE_EN_V3_AOR", 4.97922f},
    {"LINE_EN_V3_LLIP", 0.917671f},
    {"LINE_EN_V3_LEN", 18.2543f},
    {"LINE_EN_VQF_3_XC", -0.00554858f},
    {"LINE_EN_VQF_3_AC", 0.329692f},
    {"LINE_EN_VQF_3_ALIP", -0.22181f},
    {"LINE_EN_VQF_3_AOR", -0.155851f},
    {"LINE_EN_VQF_3_APH", 0.447155f},
    // English u in the one throat (2027-01-01), more open, fitted on words with u; his and, by LINE_EN_VQF_4_*, her offsets
    {"LINE_EN_V4_XC", 0.263986f},
    {"LINE_EN_V4_AC", 1.60166f},
    {"LINE_EN_V4_WC", 0.757483f},
    {"LINE_EN_V4_ALIP", 1.12501f},
    {"LINE_EN_V4_APH", 10.1787f},
    {"LINE_EN_V4_AOR", 2.25992f},
    {"LINE_EN_V4_LLIP", 2.25588f},
    {"LINE_EN_V4_LEN", 18.4479f},
    {"LINE_EN_VQF_4_XC", 0.0138424f},
    {"LINE_EN_VQF_4_AC", 0.0916699f},
    {"LINE_EN_VQF_4_ALIP", -0.342567f},
    {"LINE_EN_VQF_4_AOR", -0.792776f},
    {"LINE_EN_VQF_4_APH", 0.308168f},
    // English ɔ in the one throat (2027-01-02), fitted on words with ɔ; his and, by LINE_EN_VQF_12_*, her offsets
    {"LINE_EN_V12_XC", 0.336906f},
    {"LINE_EN_V12_AC", 0.161434f},
    {"LINE_EN_V12_WC", 2.66949f},
    {"LINE_EN_V12_ALIP", 0.657443f},
    {"LINE_EN_V12_APH", 1.53469f},
    {"LINE_EN_V12_AOR", 9.42864f},
    {"LINE_EN_V12_LLIP", 1.7731f},
    {"LINE_EN_V12_LEN", 18.2511f},
    {"LINE_EN_VQF_12_XC", 0.02187f},
    {"LINE_EN_VQF_12_AC", 0.110368f},
    {"LINE_EN_VQF_12_ALIP", -0.4723f},
    {"LINE_EN_VQF_12_AOR", 0.207504f},
    {"LINE_EN_VQF_12_APH", -0.0417745f},
    // stressed English ʌ ("cup", "drunk"), further back in the mouth with a wider throat: heard as æ or a before
    {"LINE_EN_V13_XC", 0.92662f}, {"LINE_EN_V13_AC", 6.6371f}, {"LINE_EN_V13_WC", 1.976f}, {"LINE_EN_V13_ALIP", 5.9652f},
    {"LINE_EN_V13_APH", 3.7722f}, {"LINE_EN_V13_AOR", 4.4957f}, {"LINE_EN_V13_LLIP", 2.078f}, {"LINE_EN_V13_LEN", 18.5f},
    {"LINE_EN_VQF_13_XC", 0.0048637f}, {"LINE_EN_VQF_13_AC", 0.22674f}, {"LINE_EN_VQF_13_ALIP", -0.27702f}, {"LINE_EN_VQF_13_AOR", -0.074596f},
    {"LINE_EN_VQF_13_APH", 0.57065f},
    {"LINE_EN_NG_PRE_X_AH", 0.80f}, {"LINE_EN_NG_PRE_AH_W", 0.6f},  // the ŋ after it ("young"): see puhuja.cc
    {"LINE_EN_AO_BORROW_SHARED@f", 27.0f},  // without 4: her aʊ ends on English ɔ ("out", "now": heard whole 98 of 110, with the shared one 69)
  };
  return m;
}

#endif  // PUHUJA_TUNED_DEFAULTS_H_
