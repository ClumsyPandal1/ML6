/* SPDX-License-Identifier: MIT
 * ML6 SDK — Curated GTA VI Animation Dicts & Clips (PPSA38500 v01.002.001).
 *
 * 63 live-verified clip dicts + 133 clean JOAAT-32 verified clip hashes across
 * cellphone/selfie, gestures/emotes/taunts, drinking, smoking/vaping, robbery/panic,
 * door breaching, prop carry, vehicle reactions, plus 13 dict-only pose/combat families.
 */
#pragma once
#include <stdint.h>

/* ==================== Cellphone, Camera, Selfie & Influencer Poses ==================== */
#define G6_DICT_CAM_SNAPSHOT               0x48081a78u /* ambient@iteminteraction@cellphone@rh@portrait@camera@snapshot */
#define G6_CLIP_CAM_LOOP                   0x4c633d07u /* loop (4.53s, AF_LOOP) */
#define G6_CLIP_CAM_AIM0                   0x283a8cb8u /* aim_0 (3.90s, aim straight) */
#define G6_CLIP_CAM_SNAP                   0xc5e61dddu /* snap (1.10s, take snapshot) */
#define G6_CLIP_CAM_OUTRO_OK               0x41601765u /* outro_success (2.43s, snapshot success outro) */
#define G6_DICT_FP_ZOOM_RH                 0xd0865492u /* ambient@iteminteraction@cellphone@rh@portrait@generic@zoom@male */
#define G6_CLIP_BASE_FP                    0x3b7e3405u /* base_fp (7.40s, AF_LOOP, zoomed in FP lens) */
#define G6_CLIP_PULLOUT_FP                 0x2bff8e3eu /* pullout_fp (1.87s, AF_HOLD_LAST) */
#define G6_CLIP_BASE_RELAXED               0x5451c952u /* base_relaxed (7.40s, relaxed phone zoom idle) */
#define G6_CLIP_BASE_CROUCH                0x73ff15a0u /* base_crouch (7.40s, crouched phone idle) */
#define G6_DICT_FP_ZOOM_LH                 0x4b08d6fbu /* ambient@iteminteraction@cellphone@lh@portrait@generic@zoom@female */
#define G6_CLIP_BASE_CHAIR                 0xcdc05a3fu /* base_chair (3.33s, seated phone idle) */
#define G6_DICT_FP_ZOOM_RH_F               0x732ed002u /* ambient@iteminteraction@cellphone@rh@portrait@generic@zoom@female */
#define G6_CLIP_BASE_BED                   0x0c8c99a6u /* base_bed (7.40s, bed phone idle) */
#define G6_DICT_CELLPHONE_RH               0xce7f81efu /* ambient@iteminteraction@cellphone@rh@portrait@generic */
#define G6_CLIP_VOICE_SPEAKER_R            0xf14cff5eu /* to_rh_voicecall_speaker (1.57s, AF_HOLD_LAST) */
#define G6_CLIP_MONEY_PHONE_R              0xe561e910u /* to_rh_voicecall (1.57s, AF_HOLD_LAST) */
#define G6_CLIP_MONEY_PHONE_FP             0x2f8c285eu /* to_rh_voicecall_fp (1.57s, AF_HOLD_LAST) */
#define G6_CLIP_2H_PORTRAIT                0x12426633u /* to_2h_portrait_generic (1.33s, AF_HOLD_LAST) */
#define G6_CLIP_2H_LANDSCAPE               0xe7875c35u /* to_2h_landscape_generic (2.67s, AF_HOLD_LAST) */
#define G6_CLIP_PHONE_PULLOUT              0xdefe787du /* pullout (2.60s, pull out phone) */
#define G6_CLIP_PHONE_PUTAWAY              0x8e17b20cu /* putaway (3.07s, put away phone) */
#define G6_CLIP_PHONE_CAM_REG              0x5c6d634bu /* to_rh_portrait_camera_regular (1.60s, raise camera) */
#define G6_DICT_CELLPHONE_LH               0x8ce8cbedu /* ambient@iteminteraction@cellphone@lh@portrait@generic */
#define G6_CLIP_2H_LANDSCAPE_FP            0xf6fa28b5u /* to_2h_landscape_generic_fp (2.67s, TRUE 2H _fp) */
#define G6_CLIP_VOICE_CALL_LH_FP           0x69c2eb8bu /* to_lh_voicecall_fp (1.57s, LH voicecall _fp) */
#define G6_CLIP_PHONE_SELFIE_LH            0x52a27b3fu /* to_lh_portrait_camera_selfie (0.87s, selfie camera raise) */
#define G6_CLIP_PHONE_BASE_VEH             0x786a7da8u /* base_veh (13.60s, in-vehicle phone idle) */
#define G6_DICT_CELLPHONE_HUD_RH           0x1a44e763u /* ambient@iteminteraction@cellphone@rh@portrait@hud */
#define G6_CLIP_PHONE_TEXTING              0x292eb66du /* texting_portrait (3.73s, texting loop) */
#define G6_CLIP_PHONE_TEXT_1SHOT           0xcd368af3u /* texting_oneshot (6.93s, texting oneshot) */
#define G6_CLIP_PHONE_UNLOCK               0x98bab591u /* unlock (1.20s, unlock screen) */
#define G6_CLIP_PHONE_SWIPE_L              0x4e3ec869u /* swipe_left (0.67s, swipe left) */
#define G6_CLIP_PHONE_SWIPE_R              0x04f7fe79u /* swipe_right (0.60s, swipe right) */
#define G6_CLIP_PHONE_SWIPE_UP             0xda3f2dc0u /* swipe_up (0.80s, swipe up) */
#define G6_DICT_CELLPHONE_SIDE_RH          0xe91f3b24u /* ambient@iteminteraction@cellphone@rh@heldatside */
#define G6_CLIP_PHONE_NOTIFY_RH            0xdfd166ffu /* to_rh_notification (1.00s, check notification) */
#define G6_DICT_INFLUENCER_FLEX            0x8b773c3bu /* scripted@non_interactive_events@influencer@pose_for_photo@flex@stand@1m_1f */
#define G6_CLIP_INFLUENCER_00              0x615e042du /* action_ped_00 (25.17s, male flex pose) */
#define G6_CLIP_INFLUENCER_01              0xe2c086f4u /* action_ped_01 (25.17s, female pose) */
#define G6_DICT_MIRROR_SELFIE_2F           0xa16508a8u /* scripted@non_interactive_events@selfie@mirror@2f */
#define G6_CLIP_MIRROR_SELFIE_00           0x2e6904c5u /* 2f_action_ped_00 (5.23s, mirror selfie ped 0) */
#define G6_CLIP_MIRROR_SELFIE_01           0x42492c89u /* 2f_action_ped_01 (5.23s, mirror selfie ped 1) */
#define G6_DICT_SHOP_JASON_F               0xe1122feeu /* scripted@businesses@shop@clothing_interaction@story000@jason@stand@f */
#define G6_CLIP_SHOP_IDLE                  0x71c21326u /* idle (13.00s, fitting room idle) */
#define G6_CLIP_SHOP_TURN_CW               0x60a9dcfbu /* turn_cw (5.03s, turn clockwise) */
#define G6_CLIP_SHOP_TURN_CCW              0x5461130cu /* turn_ccw (4.07s, turn counter-clockwise) */
#define G6_DICT_SHOP_LUCIA_FR              0x766ba9d1u /* scripted@businesses@shop@clothing_interaction@story000@lucia@stand@fr */
#define G6_CLIP_SHOP_ACTION_01             0x954ac549u /* action_01 (5.13s, outfit pose 1) */
#define G6_CLIP_SHOP_BIG_ACT_01            0x8e84e9f9u /* big_action_01 (3.97s, big outfit pose 1) */
#define G6_DICT_STAND_FLIRTY_F             0xc2a9d045u /* ambient@scenarios@stand@flirty@female_a@average@base@lod */
#define G6_CLIP_BASE                       0x44e21c90u /* base (4.00s, generic base pose) */

/* ==================== Gestures, Emotes, Taunts, Clapping & Shouting (use UpperBodyFeathered_Filter 0x0FCDD409) ==================== */
#define G6_DICT_M_SHOVER                   0xa7e58e6fu /* gameplay@gestures@amb@male@street@shover@standing */
#define G6_CLIP_DUAL_BICEP_LR              0xc05f08e0u /* shov_neutr_bicep_fronthigh_lr_001 (6.43s, 2H bicep flex) */
#define G6_CLIP_DUAL_CLAP_LR               0xbfb06dbbu /* shov_neutr_mock_claphands_frontmid_lr_003 (4.00s, 2H mocking clap) */
#define G6_CLIP_WIPE_TEARS_LR              0x6b8d2eebu /* shov_frustr_touchface_frontmid_lr_002 (5.37s, 2H wipe tears) */
#define G6_CLIP_SELFIE_PHONE_L             0x6d1ddb23u /* shov_phone_disc_nearmouth_frontmid_l_001 (4.23s, 1H-L phone talk) */
#define G6_CLIP_SHOV_MIDFINGER_LR          0x0bfb3803u /* shov_ang_midfinger_frontmid_lr_001 (2.97s, 2H middle finger) */
#define G6_CLIP_SHOV_MIDFINGER_R           0xf89058dcu /* shov_ang_midfinger_frontmid_r_002 (3.93s, 1H-R middle finger) */
#define G6_CLIP_SHOV_BECKON_LR             0x50c4e4f5u /* shov_ang_beckon_frontmid_lr_001 (2.60s, angry beckon) */
#define G6_CLIP_SHOV_CHEER_LR              0xd0eef4d7u /* shov_hap_cheer_frontmid_lr_001 (2.50s, happy cheer) */
#define G6_CLIP_SHOV_LAUGH_R               0x5ac1b0e6u /* shov_happy_laugh_frontmid_r_01 (6.33s, street laugh) */
#define G6_CLIP_SHOV_MOCK_R                0x6eb6892au /* shov_agg_mock_frontmid_r_001 (4.87s, aggressive taunt) */
#define G6_CLIP_SHOV_SHRUG_LR              0x102b374du /* shov_frustr_shrug_frontmid_lr_001 (3.60s, frustrated shrug) */
#define G6_DICT_M_STREET                   0xc4aa0577u /* gameplay@gestures@amb@male@street@standing */
#define G6_CLIP_M_WAVE_R                   0x2f20aea8u /* mst_neutr_wave_fronthigh_r_002 (3.40s, casual wave) */
#define G6_CLIP_M_CHEER_LR                 0x9cd91462u /* mst_pos_cheer_fronthigh_lr_002 (3.17s, 2H street cheer) */
#define G6_CLIP_M_DEFUSE_LR                0xd83098c1u /* mst_neutr_defuse_frontmid_lr_001 (4.67s, calm down / defuse) */
#define G6_CLIP_M_DISMISS_R                0x6bd21c74u /* mst_neg_dismiss_fronthigh_r_001 (3.00s, dismissive wave-off) */
#define G6_DICT_F_SHOUTER                  0x7daba8f8u /* gameplay@gestures@amb@female@neutral@shouter@standing */
#define G6_CLIP_DUAL_STOP_LR               0x8e68af59u /* shout_neutr_stop_fronthigh_lr_001 (5.00s, 2H stop) */
#define G6_CLIP_SHOUT_LOOP_LR              0xf7f7070bu /* shout_neutr_loop_lr_001 (9.53s, 2H shouting loop) */
#define G6_CLIP_SHOUT_LAUGH_LR             0x56e2eabfu /* shout_hap_laugh_frontmid_lr_001 (5.00s, big laugh) */
#define G6_CLIP_SHOUT_GREET_R              0x6ad5c91eu /* shout_neutr_greet_fronthigh_r_002 (4.83s, high wave greet) */
#define G6_CLIP_SHOUT_POINT_R              0xc4ce145fu /* shout_ang_point_frontmid_r_001 (5.17s, angry finger point) */
#define G6_DICT_F_NEUTRAL                  0x86191bfeu /* gameplay@gestures@amb@female@neutral@standing */
#define G6_CLIP_F_SHRUG_LR                 0xc82a05b4u /* fnu_con_shrug_frontmid_lr_001 (4.47s, confused shrug) */
#define G6_CLIP_F_OPENARMS_LR              0xe1e9aa68u /* neut_defuse_openarms_sidelow_lr_001 (4.83s, open arms defuse) */
#define G6_CLIP_F_CHEER_FIST_LR            0x0447eef6u /* neut_cheer_fist_frontlow_lr_001 (2.87s, fist pump cheer) */
#define G6_DICT_F_COMMON                   0xe29025e8u /* gameplay@gestures@amb@female@common@standing */
#define G6_CLIP_F_GREET_R                  0x94645f1bu /* f_pos_greet_frontmid_r_001 (2.83s, friendly greet) */
#define G6_CLIP_F_LAUGH_LR                 0x5042676cu /* f_pos_laugh_frontmid_lr_002 (5.40s, laugh) */
#define G6_CLIP_F_MOCK_WAVE_LR             0xd1e43e46u /* f_mock_wave_fronthigh_lr_001 (3.83s, mocking wave) */
#define G6_CLIP_F_PLEAD_LR                 0x57c2b93bu /* f_scar_plead_frontmid_lr_001 (5.57s, scared pleading) */
#define G6_CLIP_F_CHEER_LR                 0x23e617f1u /* f_cheer_punct_fronthigh_lr_001 (3.53s, cheer) */
#define G6_DICT_GESTURES_COMMON            0x29f48f2fu /* gameplay@gestures@common */
#define G6_CLIP_BOW_POLITE                 0x2a850123u /* polite_bow_001 (2.67s, polite bow) */
#define G6_CLIP_GREET_POS                  0xef661811u /* positive_greet_001 (2.03s, positive greet) */
#define G6_CLIP_LAUGH_POS                  0xffd4cc76u /* positive_laugh_001 (2.93s, positive laugh) */
#define G6_CLIP_NOD_POS                    0x62d12126u /* pos_nod_001 (5.37s, positive nod) */
#define G6_CLIP_NOD_AGG                    0x4fcb585eu /* agg_nod_001 (2.50s, aggressive nod) */
#define G6_CLIP_HEADSHAKE_FRUSTR           0x5ab49a33u /* frustr_headshake_001 (3.87s, frustrated headshake) */
#define G6_CLIP_MOCK_NEG                   0xe92371afu /* negative_mocking_001 (4.17s, mocking gesture) */
#define G6_DICT_GESTURES_GENDER            0x38ab5d47u /* gameplay@gestures@common@gender */
#define G6_CLIP_MIDFINGER_LR_01            0x930a0efeu /* sr_ang_midfinger_frontmid_lr_001 (3.87s, 2H middle finger) */
#define G6_CLIP_MIDFINGER_LR_02            0xbcbf6268u /* sr_ang_midfinger_frontmid_lr_002 (4.80s, 2H middle finger alt) */
#define G6_CLIP_FISTHOLD_LR                0xd21a58e6u /* sr_ang_fisthold_frontmid_lr_002 (4.43s, angry raised fists) */
#define G6_CLIP_MOCK_IMITATE_LR            0x211104f4u /* sr_mock_imitate_frontmid_lr_002 (4.17s, mocking imitation) */
#define G6_CLIP_SR_GREET_R                 0xa6c7d805u /* sr_neutr_greet_frontmid_r_002 (3.73s, greet) */
#define G6_CLIP_SR_SHRUG_LR                0x6ba9517au /* sr_con_shrug_sidemid_lr_001 (3.30s, shrug) */
#define G6_DICT_GESTURES_ITALIAN           0x397d3da3u /* gameplay@gestures@common@gender@italian@standing */
#define G6_CLIP_ITALIAN_PINCH_LR           0x61f32728u /* it_app_pinch_frontmid_lr_001 (4.00s, Italian hand pinch) */
#define G6_CLIP_DEVIL_HORNS_R              0xf41eaa20u /* it_ins_horns_frontmid_r_001 (3.50s, devil horns salute) */

/* ==================== Drinking & Smoking (Cans, Shotgunning, Cups, Glasses, Cigarettes & Vapes) ==================== */
#define G6_DICT_DRINK_CAN_2H               0xdbe8d954u /* ambient@iteminteraction@drink@can@righthand@male */
#define G6_CLIP_DRINK_2H_HIGH              0x8c2f6881u /* intro_2h_high (5.47s, 2H high can open) */
#define G6_CLIP_DRINK_CAN_1H               0x0c374d46u /* intro_1h (6.33s, 1H can open) */
#define G6_CLIP_DRINK_CAN_CHUG             0x5f026684u /* chug_b (9.07s, chug can) */
#define G6_CLIP_DRINK_CAN_TOSS             0x43559544u /* chug_a_toss (10.10s, chug & toss can) */
#define G6_CLIP_DRINK_SHOTGUN_SLAM         0x255890ecu /* shotgun_slam_discard_low (10.20s, shotgun beer & slam) */
#define G6_DICT_DRINK_CAN_LH               0xc49a4af7u /* ambient@iteminteraction@drink@can@lefthand@male */
#define G6_CLIP_DRINK_SHOTGUN              0xb4868845u /* shotgun (9.90s, shotgun beer can) */
#define G6_CLIP_DRINK_SIP                  0x888d3326u /* drink_sip (3.90s, can sip) */
#define G6_CLIP_DRINK_FIZZY                0x1743fe35u /* intro_2h_fizzy (5.77s, fizzy can spray) */
#define G6_DICT_DRINK_CYL_MID              0x019fcb87u /* ambient@iteminteraction@generic@rh@drink@cylinder@mid */
#define G6_CLIP_DRINK_BASE_DUAL            0x9199d463u /* base_dual (4.00s, 2H drink loop) */
#define G6_CLIP_DRINK_BIG                  0xb8bdc496u /* drink_big (6.53s, big drink) */
#define G6_CLIP_DRINK_CHUG_WIPE            0x85f300c2u /* chug_c_wipe (7.50s, chug & mouth wipe) */
#define G6_DICT_DRINK_CUP_RH               0x4b571e33u /* ambient@iteminteraction@drink@fastfoodcup@righthand@male */
#define G6_CLIP_CUP_PLAY_STRAW             0xfc6a1803u /* play_with_straw (12.17s, play with straw) */
#define G6_CLIP_CUP_BRAIN_FREEZE           0x2a3bb723u /* brain_freeze_quick (9.67s, brain freeze reaction) */
#define G6_CLIP_CUP_BREAK_ICE              0xd1b54418u /* break_ice (12.13s, shake/break cup ice) */
#define G6_CLIP_CUP_CHUG                   0xdacc1516u /* chug (10.10s, chug fast-food cup) */
#define G6_DICT_DRINK_GLASS_M              0x81658beau /* ambient@iteminteraction@drink@glass@righthand@male */
#define G6_CLIP_GLASS_MEDIUM               0xf6fd6d0du /* drink_medium (5.40s, drink from glass) */
#define G6_CLIP_GLASS_SMALL                0x9b5ecd85u /* drink_small (5.00s, small glass sip) */
#define G6_DICT_DRINK_GLASS_F              0x587f7f70u /* ambient@iteminteraction@drink@glass@righthand@female@storyped@mid */
#define G6_CLIP_GLASS_CHUG_A               0x48c33a06u /* chug_a (7.07s, female glass chug) */
#define G6_DICT_SMOKE_CIG_M                0x883e04e0u /* ambient@iteminteraction@smoke@cigarette@righthand@male@overhandgrip */
#define G6_CLIP_CIG_INTRO                  0xda8f5f53u /* intro (10.47s, light cigarette) */
#define G6_CLIP_CIG_INTRO_QUICK            0x53c62b55u /* intro_quick (7.50s, quick light) */
#define G6_CLIP_CIG_DRAG                   0x65546ed4u /* drag_1 (8.43s, cigarette drag) */
#define G6_CLIP_CIG_ASH                    0xffd7d89fu /* ash_1 (4.03s, flick cigarette ash) */
#define G6_CLIP_CIG_FINISH                 0xcb6420e3u /* finish (6.63s, stub out cigarette) */
#define G6_DICT_SMOKE_VAPE_M               0xcaa165c5u /* ambient@iteminteraction@smoke@ecigarette@righthand@male@overhandgrip */
#define G6_CLIP_VAPE_SMOKE_A               0x20106a34u /* smoke_a (13.33s, long vape hit) */
#define G6_CLIP_VAPE_SMOKE_B               0x1253cebbu /* smoke_b (3.57s, short vape puff) */
#define G6_CLIP_VAPE_PULL                  0x14e85d1bu /* pull (7.23s, vape pull) */
#define G6_DICT_SMOKE_VAPE_F               0x77c23f4bu /* ambient@iteminteraction@smoke@ecigarette@righthand@female@overhandgrip */
#define G6_CLIP_VAPE_DRAG_AWAY             0xb3c86d2cu /* drag_putaway (6.57s, vape drag & put away) */

/* ==================== Intimidation, Robbery, Panic, Door Breaching & Prop Carry ==================== */
#define G6_DICT_ROB_REGISTER_M             0x4683bcc6u /* ambient@scenarios@prop@cashregister@shopkeeper@registeropen@timid@male_a@average@trans */
#define G6_CLIP_ROB_MONEY_LEFT             0x39abf8b4u /* registeropen_trans_registeropen_1_moneyontocounterleft (2.17s, put cash on counter) */
#define G6_CLIP_ROB_MONEY_RIGHT            0x0b4b1b9bu /* registeropen_trans_registeropen_1_moneyontocounterright (2.07s, put cash right) */
#define G6_DICT_ROB_EXIT_F                 0xb84b3d42u /* ambient@scenarios@prop@cashregister@shopkeeper@registeropen@timid@female_a@average@stand_exit_robfinish */
#define G6_CLIP_ROB_FINISH                 0x57fca786u /* exit_front_robfinish (3.03s, robbery finish exit) */
#define G6_DICT_INTIM_TIMID_FWD            0xb8b0c253u /* gameplay@interaction_ped@intimidation@on_foot@react@timid@high@in_place@fwd */
#define G6_CLIP_INTIM_REACT_B              0x710e7be7u /* react_b (3.90s, timid intimidation react) */
#define G6_CLIP_INTIM_REACT_D              0x99accd1fu /* react_d (4.30s, timid intimidation react alt) */
#define G6_DICT_INTIM_TOUGH_FWD            0x5ce05116u /* gameplay@interaction_ped@intimidation@on_foot_tough@react@normal@high@in_place@fwd */
#define G6_CLIP_INTIM_REACT_A              0xfe529671u /* react_a (3.83s, tough intimidation react) */
#define G6_DICT_INTIM_FROM_KNEES           0xebba899eu /* gameplay@interaction_ped@intimidation@on_knees@transition@to_on_foot@in_place@direct */
#define G6_CLIP_GETUP_A                    0xd0c6d23du /* to_on_foot_a (3.00s, stand up from knees) */
#define G6_DICT_INTIM_FROM_ASS             0x7b256c06u /* gameplay@interaction_ped@intimidation@on_ass@transition@to_on_foot@in_place@direct */
#define G6_CLIP_GETUP_B                    0xc67cbda9u /* to_on_foot_b (4.33s, stand up from ground) */
#define G6_DICT_PANIC_STOP_M               0xce606e82u /* gameplay@locomotion@male_generic@emotion@panic@standing@reaction_walk_stop */
#define G6_CLIP_PANIC_STOP_FWD             0x23d80144u /* stop_fwd_lf_-45 (6.17s, panic stop reaction) */
#define G6_DICT_DOOR_KICK_FAIL             0xa397b976u /* gameplay@interaction_doors@locked@generic@break@static@normal@fail@kick */
#define G6_CLIP_DOOR_KICK_0                0xd3cc8534u /* kick_0 (3.20s, kick locked door) */
#define G6_DICT_DOOR_BARGE_FAIL            0xd1be4f04u /* gameplay@interaction_doors@locked@generic@break@static@normal@fail@barge */
#define G6_CLIP_DOOR_BARGE_0               0x29ec69aau /* barge_0 (3.57s, shoulder barge locked door) */
#define G6_DICT_DOOR_BARGE_COMBAT          0x17d6f297u /* gameplay@interaction_doors@unlocked@generic@barge_combat@handle_r@hand_l */
#define G6_CLIP_DOOR_COMBAT_FWD            0xb04d1d07u /* rf_left_-45 (1.97s, combat door breach) */
#define G6_DICT_DOOR_PEEK_HEAD             0x3d28a01au /* gameplay@interaction_doors@partial@head_look */
#define G6_CLIP_DOOR_PEEK_LRL              0x7a5e3685u /* cautious_crouch_lrl (2.00s, cautious door peek) */
#define G6_DICT_PROP_CARRY_RH              0xb7a7df4eu /* gameplay@interaction_prop@carry@sml_item_generic@default@rh */
#define G6_CLIP_PROP_GRIP                  0x6fad1258u /* grip (0.03s, small item grip) */
#define G6_CLIP_PROP_DROP                  0x111e3fa4u /* drop (2.47s, drop small item) */
#define G6_DICT_PROP_CARRY_LH              0x43770d62u /* gameplay@interaction_prop@carry@sml_item_generic@alternate@lh */
#define G6_CLIP_PROP_DROP_2H               0xae6a8e73u /* drop_both_hands (2.47s, 2H drop item) */
#define G6_DICT_PROP_TOSS_RH               0xf321e9eau /* gameplay@interaction_ped@handover@toss@casual@give@stand@rh@hold_rh */
#define G6_CLIP_PROP_TOSS_FWD              0xac693de5u /* h100_r0_d0 (2.70s, casual item toss forward) */
#define G6_DICT_DISCARD_CRUMPLE_RH         0xd10ac66eu /* ambient@iteminteraction@generic@rh@discard@crumple@quick */
#define G6_CLIP_DISCARD_CRUMPLE            0xa56b09f2u /* discard (2.70s, crumple & discard prop) */

/* ==================== Vehicle In-Seat Conversation, Shunts, Crashes & Underwater ==================== */
#define G6_DICT_VEH_CONV_PICKUP            0x4e5085f2u /* gameplay@vehicles@car@in_seat@pickup@default@front_left@normal@idle_conversation@interior */
#define G6_CLIP_VEH_IDLE_LOOP              0x72590675u /* idle_loop (11.97s, in-car conversation loop) */
#define G6_CLIP_VEH_IDLE_RIGHT             0x5a09514cu /* idle_loop_right (11.97s, talk to passenger) */
#define G6_DICT_VEH_SHUNT_FRONT            0x95d55025u /* gameplay@vehicles@car@in_seat@standard@default@front_left@normal@reactions@shunt@large_from_front */
#define G6_CLIP_VEH_SHUNT_01               0x514089cbu /* shunt_01 (3.37s, heavy front impact) */
#define G6_CLIP_VEH_SHUNT_02               0x63db2f00u /* shunt_02 (3.53s, heavy front impact alt) */
#define G6_DICT_VEH_CRASH_INJURED          0xefe8fc76u /* gameplay@vehicles@car@in_seat@truck@default@front_left@normal@reactions@crash_reaction@injured */
#define G6_CLIP_VEH_CRASH_REACT            0x541ff918u /* reaction_01 (6.57s, injured crash reaction) */
#define G6_DICT_VEH_CRASH_KO               0x3d727dafu /* gameplay@vehicles@car@in_seat@truck@default@front_left@normal@reactions@crash_reaction@unconscious */
#define G6_DICT_VEH_DROWNING               0xf0752f14u /* gameplay@vehicles@car@in_seat@standard@default@front_right@normal@reactions@drowning */
#define G6_CLIP_VEH_UNDERWATER             0x9cb6948eu /* idle_underwater (7.17s, trapped underwater idle) */

/* ==================== Live Scenario & Combat Dicts (Dict-Only in Snapshot; Clips Not Dumped) ==================== */
#define G6_DICT_SIT_CHAIR_DRINK_F          0xb8ed4343u /* ambient@scenarios@sit@chair@attable@drink@female_a@average@base */
#define G6_DICT_SIT_BARSTOOL_M             0x40116a45u /* ambient@scenarios@sit@barstool@atbar@waiting@male_a@average@base */
#define G6_DICT_SIT_BENCH_PHONE_F          0xd42fb1dbu /* ambient@scenarios@sit@bench@cellphone@female_a@average@base */
#define G6_DICT_LEAN_WALL_M                0xf610c427u /* ambient@scenarios@lean@wall@back@male_a@average@base */
#define G6_DICT_LEAN_WALL_PHONE_M          0x0ffe1caau /* ambient@scenarios@lean@wall@back@cellphone@male_b@average@base */
#define G6_DICT_LEAN_COUNTER_F             0xd2c0dbb5u /* ambient@scenarios@lean@counter@female_a@average@base */
#define G6_DICT_KNEEL_INSPECT_M            0x9bcf81ecu /* ambient@scenarios@kneel@inspect@male_a@average@base@lod */
#define G6_DICT_COWER_CHAIR_F              0x0f63df60u /* ambient@scenarios@cower@chair@med@female_b@average@base */
#define G6_DICT_COWER_BARSTOOL_M           0x023c2361u /* ambient@scenarios@cower@barstool@atbar@high@male_a@average@base */
#define G6_DICT_MELEE_SLAP_M               0x335cc5a1u /* gameplay@melee@unarmed@chr_base_male@escalation@slap */
#define G6_DICT_MELEE_SLAP_F               0x00928b2cu /* gameplay@melee@unarmed@chr_base_female@escalation@slap */
#define G6_DICT_MELEE_HIT_REACTS           0x11d092afu /* gameplay@melee@unarmed@hit_reacts@variations */
#define G6_DICT_FLINCH_RIFLE_M             0x1137a08eu /* gameplay@ai_combat@gang_m@longarm@base@standing@flinch@upper@idle@stance_nw@hold@min@overhead */
