/* SPDX-License-Identifier: MIT
 * ML6 SDK — RAGE 9 Natives, Structs & Engine Helpers
 * Target: GTA VI PS5 (PPSA38500 v01.002.001).
 *
 * RVAs and argument offsets were checked against eboot.bin disassembly.
 * Complex animation/speech interiors and runtime behavior still require live validation.
 *
 * IMPORTANT RAGE 9 DIFFERENCES VS GTA V:
 *   1. Entity handles are 16 bytes (gta6_handle_t { lo, hi }), NOT 32-bit ints
 *   2. Vector3 args & returns are 16-byte aligned (float x, y, z, w) Always pass a 16B ret buffer
 *   3. Headings/angles are in RADIANS ([0, 2*pi]), NOT degrees
 *   4. TASK_SCRIPTED_ANIMATION blend times are in SECONDS, NOT blend rates
 *   5. Weather & camera shake names take 32-bit JOAAT hashes, NOT const char*
 *   6. UI Toast persistent flag is set ONLY when duration == -1.0f exactly
 *   7. Wanted level supports up to 6 STARS (LAW::SET_WANTED_LEVEL 0..6)
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>
#include <gta6/memory_map.h>

/* ==================== Verified RAGE 9 Native RVAs ==================== */

/* Player, Target & Wanted (6-Star LAW System) */
#define G6_NAT_PLAYER_PED_ID            0x06C7C1D0u /* () -> handle16 */
#define G6_NAT_GET_PLAYER_PED           0x06C7C270u /* (i32 idx: 0 or 0xFF) -> handle16 */
#define G6_NAT_GET_TARGET_ENT           0x06C83F00u
#define G6_NAT_GET_INTERACT_TARGET      0x06C87290u
#define G6_NAT_SET_WANTED_LEVEL         0x06BBBEA0u /* (i32 stars 0..6; 0 clears wanted) */
#define G6_NAT_GET_WANTED_LEVEL         0x06BBBB20u /* () -> i32 stars (0..6) */
#define G6_NAT_SET_WANTED_SCORE         0x06BBBF00u /* (i32 score) */

/* Streaming & Models (64-bit MurmurHash3-x64-128 low-64, seed 0) */
#define G6_NAT_REQUEST_MODEL            0x06CD1E10u /* (u64 modelHash) */
#define G6_NAT_HAS_MODEL_LOADED         0x06CD2B10u /* (u64 modelHash) -> bool */
#define G6_NAT_SET_MODEL_NO_LONGER_NEED 0x06CD6590u /* (u64 modelHash) */
#define G6_NAT_IS_MODEL_VALID           0x06CD16B0u /* (u64 modelHash) -> bool */
#define G6_NAT_IS_MODEL_IN_CDIMAGE      0x06CD1C90u /* (u64 modelHash) -> bool */
#define G6_NAT_IS_MODEL_A_VEHICLE       0x06CD29B0u /* (u64 modelHash) -> bool */
#define G6_NAT_IS_MODEL_A_PED           0x06CD2250u /* (u64 modelHash) -> bool */
#define G6_NAT_REQUEST_ANIM_DICT        0x06CD12E0u /* (u32 dictJoaat) */
#define G6_NAT_HAS_ANIM_DICT_LOADED     0x06CD1940u /* (u32 dictJoaat) -> bool */
#define G6_NAT_REMOVE_ANIM_DICT         0x06CD0D30u /* (u32 dictJoaat) */
#define G6_NAT_DOES_ANIM_DICT_EXIST     0x06CD1830u /* (u32 dictJoaat) -> bool */
#define G6_NAT_REQUEST_CLIP_SET         0x06CD0E60u /* (u32 clipSetHash) */
#define G6_NAT_HAS_CLIP_SET_LOADED      0x06CD1500u /* (u32 clipSetHash) -> bool */
#define G6_NAT_REMOVE_CLIP_SET          0x06CD0B80u /* (u32 clipSetHash) */

/* Entities, Coordinates, Health, Physics, Flags & Lifecycle */
#define G6_NAT_DOES_ENTITY_EXIST        0x06B5D230u /* (handle16) -> bool */
#define G6_NAT_GET_ENTITY_MODEL         0x06B5C1A0u /* (handle16) -> u64 murmur64 */
#define G6_NAT_GET_ENTITY_COORDS        0x06B5D2E0u /* (handle16, i32 alive) -> vec16 (16B) */
#define G6_NAT_SET_ENTITY_COORDS        0x06B5E540u /* (handle16, vec16, i32 a,b,c,d, f32 zOff) */
#define G6_NAT_SET_ENTITY_COORDS_NO_OFF 0x06B69AE0u /* (handle16, vec16, i32 x,y,z, f32 p) */
#define G6_NAT_SET_ENTITY_COORDS_HDG    0x06B6C720u /* (handle16, vec16, f32 rad, i32 a,b, f32 p) */
#define G6_NAT_GET_ENTITY_HEADING       0x06B5EAF0u /* (handle16) -> f32 radians */
#define G6_NAT_SET_ENTITY_HEADING       0x06B5FA60u /* (handle16, f32 rad) */
#define G6_NAT_GET_ENTITY_ROTATION      0x06B60530u /* (handle16, i32 order) -> vec16 (16B) */
#define G6_NAT_GET_ENTITY_FWD_VEC       0x06B67370u /* (handle16) -> vec16 (16B) */
#define G6_NAT_GET_OFFSET_WORLD_COORDS  0x06B73DC0u /* (handle16, vec16 off) -> vec16 (16B) */
#define G6_NAT_GET_OFFSET_GIVEN_WORLD   0x06B75F90u /* (handle16, vec16 worldPos) -> vec16 (16B) */
#define G6_NAT_SET_ENTITY_VELOCITY      0x06B61490u /* (handle16, vec16 vel) */
#define G6_NAT_GET_ENTITY_HEIGHT_GND    0x06B6CD60u /* (handle16, i32 flag) -> f32 */
#define G6_NAT_GET_GROUND_Z             0x06BCFE30u /* (vec16 pos, f32 *outZ, vec16 *outNorm) -> bool */
#define G6_NAT_SET_ENTITY_HEALTH        0x06B5E690u /* (handle16, i32 hp, handle16 instigator, i32 p3,p4) */
#define G6_NAT_GET_ENTITY_HEALTH        0x06B5D3F0u /* (handle16) -> i32 */
#define G6_NAT_GET_ENTITY_MAX_HEALTH    0x06B62670u /* (handle16) -> i32 */
#define G6_NAT_GET_PED_MAX_HEALTH       0x06C3C8E0u /* (handle16 ped) -> i32 */
#define G6_NAT_IS_ENTITY_DEAD           0x06B68E40u /* (handle16) -> bool */
#define G6_NAT_IS_ENTITY_A_PED          0x06B5B4F0u /* (handle16) -> bool */
#define G6_NAT_IS_ENTITY_A_VEHICLE      0x06B5EDB0u /* (handle16) -> bool */
#define G6_NAT_IS_ENTITY_AN_OBJECT      0x06B5EE70u /* (handle16) -> bool */
#define G6_NAT_GET_ENTITY_TYPE          0x06B5BA70u /* (handle16) -> i32 (2=veh, 3=ped, 4=obj) */
#define G6_NAT_SET_ENTITY_FLAG_BIT11    0x06B71BA0u /* (handle16, bool): [ent+0xEC] bit 11 (NOT invincibility) */
#define G6_NAT_FREEZE_ENTITY_POSITION   0x06B641E0u /* (handle16, bool freeze) */
#define G6_NAT_SET_ENTITY_INVINCIBLE    0x06B63A70u /* (handle16, bool inv) — Ped ModStack attr 1 / ECS+0x4F bit 4 */
#define G6_NAT_SET_ENTITY_CAN_BE_DMG    0x06B65820u /* (handle16, bool canDmg) — ECS+0x4F bit 4 directly */
#define G6_NAT_GET_ENTITY_CAN_BE_DMG    0x06B64FB0u /* (handle16) -> bool */
#define G6_NAT_SET_ENTITY_ONLY_PLY_DMG  0x06B70D20u /* (handle16, bool onlyPly) */
#define G6_NAT_SET_ENTITY_VISIBLE       0x06B60110u /* (handle16, bool vis) */
#define G6_NAT_IS_ENTITY_VISIBLE        0x06B5E3A0u /* (handle16) -> bool */
#define G6_NAT_SET_ENTITY_COLLISION     0x06B76C60u /* (handle16, bool col, bool keepPhys) */
#define G6_NAT_SET_ENTITY_ALPHA         0x06B5CA20u /* (handle16, i32 alpha 0..255, bool skin) */
#define G6_NAT_GET_ENTITY_ALPHA         0x06B5C0C0u /* (handle16) -> i32 (0..255) */
#define G6_NAT_RESET_ENTITY_ALPHA       0x06B5F860u /* (handle16) */
#define G6_NAT_IS_ENTITY_ATTACHED       0x06B67140u /* (handle16) -> bool */
#define G6_NAT_GET_CLOSEST_OBJ_TYPE     0x06C19A60u
#define G6_NAT_ATTACH_ENTITY            0x06B63BB0u
#define G6_NAT_DETACH_ENTITY            0x06B5B310u
#define G6_NAT_DELETE_ENTITY            0x06B6CA10u /* (handle16) — prefer typed DELETE_PED/VEH/OBJ below */
#define G6_NAT_DELETE_PED               0x06C33B20u /* (handle16 *pedPtr) — deletes & zeros *pedPtr */
#define G6_NAT_DELETE_VEHICLE           0x06D92340u /* (handle16 *vehPtr) — deletes & zeros *vehPtr */
#define G6_NAT_DELETE_OBJECT            0x06C17650u /* (handle16 *objPtr) — deletes & zeros *objPtr */
#define G6_NAT_SET_ENT_NO_LONGER_NEED   0x06B6C5E0u /* (handle16 *entPtr) — releases & zeros *entPtr */
#define G6_NAT_APPLY_FORCE_TO_ENTITY    0x06B61E40u
#define G6_NAT_GET_PED_BONE_INDEX       0x06C3C5B0u /* (handle16 ped, u32 boneJoaat) -> i32 */
#define G6_NAT_CREATE_PED               0x06CE3DC0u /* UNSAFE directly (promise frame); use g6_create_ped()! */
#define G6_FN_SPAWN_PED_RVA             0x06C78C90u /* Direct engine CPedFactory::EnqueueCreatePed (no promise!) */

/* Animation & Ped / NPC Tasks */
#define G6_NAT_TASK_SCRIPTED_ANIM       0x06D3E140u /* (handle16 ped, g6_scripted_anim_params_t*) */
#define G6_NAT_STOP_ANIM_TASK           0x06D1D1C0u /* (handle16 ped, u32 dict, u32 clip, f32 blendOut) */
#define G6_NAT_IS_ENTITY_PLAYING_ANIM   0x06B63630u /* (handle16 ent, u32 dict, u32 clip, i32 flag=1) -> bool */
#define G6_NAT_GET_ENTITY_ANIM_TIME     0x06B6B990u /* (handle16 ent, u32 dict, u32 clip, i32 flag=1) -> f32 */
#define G6_NAT_TASK_COMBAT_PED          0x06D1BF30u
#define G6_NAT_CLEAR_PED_TASKS          0x06D2F5C0u
#define G6_NAT_CLEAR_PED_TASKS_IMMED    0x06D1DB30u /* (handle16 ped, i32 bFlag=0) */
#define G6_NAT_TASK_TURN_TO_FACE_ENT    0x06D2DBC0u /* (handle16 ped, handle16 target, i32 durMs) */
#define G6_NAT_TASK_LOOK_AT_ENTITY      0x06D3C3F0u /* (handle16 ped, handle16 target, i32 durMs, i32 flags, i32 prio) */
#define G6_NAT_TASK_LOOK_AT_COORD       0x06D39BA0u /* (handle16 ped, vec16 coord, i32 durMs, i32 flags, i32 prio) */
#define G6_NAT_TASK_HANDS_UP            0x06D1CBF0u /* (handle16 ped, i32 durMs, handle16 facePed, i32 tFace, i32 flags) */
#define G6_NAT_TASK_SMART_FLEE_COORD    0x06D3EE10u /* (handle16 ped, vec16 coord, f32 safeDist, i32 fleeMs, ...) */
#define G6_NAT_TASK_ENTER_VEHICLE       0x06AEF050u /* (handle16 ped, handle16 veh, i32 timeoutMs, i32 seat, f32 speed, i32 flags) */
#define G6_NAT_TASK_WARP_INTO_VEHICLE   0x06AF1830u /* (handle16 ped, handle16 veh, i32 seat: -1=drv,0=pass,-2=any) */
#define G6_NAT_TASK_LEAVE_ANY_VEHICLE   0x06D2D810u /* (handle16 ped, i32 delayMs, i32 flags) */
#define G6_NAT_TASK_WANDER_STANDARD     0x06D1F820u /* (handle16 ped) */
#define G6_NAT_TASK_WANDER_IN_AREA      0x06D26980u /* (handle16 ped, vec16 center, f32 rad, f32 minW, f32 maxW, i32 flags) */
#define G6_NAT_TASK_FOLLOW_NAVMESH      0x06D31290u /* (handle16 ped, vec16 pos, u64 unused, i32 navFlags) */
#define G6_NAT_TASK_GO_TO_COORD_ANY     0x06D30FF0u /* (handle16 ped, vec16 pos, f32 speed, handle16 veh, u64, i32 drvFlags, f32 stopRange) */

/* Vehicles & Weapons */
#define G6_NAT_GET_VEHICLE_PED_IS_IN    0x06AEEB50u /* (handle16 ped, i32 includeLast) -> handle16 veh */
#define G6_NAT_GET_VEHICLE_PED_USING    0x06C387D0u /* (handle16 ped) -> handle16 veh */
#define G6_NAT_GET_VEHICLE_PED_ENTERING 0x06C38DD0u /* (handle16 ped) -> handle16 veh */
#define G6_NAT_GET_PED_LAST_VEHICLE     0x06C3A890u /* (handle16 ped) -> handle16 veh */
#define G6_NAT_GET_PLAYERS_LAST_VEHICLE 0x06D9F040u /* () -> handle16 veh */
#define G6_NAT_IS_PED_ON_FOOT           0x06C35ED0u /* (handle16 ped) -> bool */
#define G6_NAT_CREATE_VEHICLE           0x06D98BF0u /* async vehicle spawner (heading in radians) */
#define G6_NAT_SET_VEHICLE_ENGINE_ON    0x06D9ABF0u /* (handle16 veh, bool on, bool instant, ...) */
#define G6_NAT_SET_VEHICLE_FWD_SPEED    0x06DA6830u /* (handle16 veh, f32 speed, i32 flag=0) */
#define G6_NAT_SET_VEHICLE_DEFORM_FIXED 0x06D9A4C0u /* (handle16 veh) */
#define G6_NAT_GIVE_WEAPON_TO_PED       0x06D860F0u /* async weapon grant */
#define G6_NAT_GET_CURRENT_PED_WEAPON   0x06D7D7E0u /* (handle16 ped, u32 *outHash, i32 slot, i32 useTarget) -> bool */
#define G6_NAT_GET_SELECTED_PED_WEAPON  0x06D7F860u /* (handle16 ped) -> u32 weaponHash */
#define G6_NAT_SET_CURRENT_PED_WEAPON   0x06D7EBC0u /* (handle16 ped, u32 hash, bool equipNow, i32 slot, ...) */
#define G6_NAT_HAS_PED_GOT_WEAPON       0x06D7E830u /* (handle16 ped, u32 weaponHash) -> bool */
#define G6_NAT_SET_INFINITE_AMMO_CLIP   0x06D83800u /* (handle16 ped, bool enable) */
#define G6_NAT_GET_INFINITE_AMMO_CLIP   0x06D825B0u /* (handle16 ped) -> bool */
#define G6_NAT_SET_INFINITE_AMMO        0x06D7CBC0u /* (handle16 ped, bool enable) */
#define G6_NAT_GET_INFINITE_AMMO        0x06D7C2E0u /* (handle16 ped) -> bool */
#define G6_NAT_SET_PED_LOADOUT          0x06D7A0B0u /* (handle16 ped, u32 loadoutHash, ...) */

/* Camera, First-Person POV & DualSense Haptics */
#define G6_NAT_SET_FIRST_PERSON         0x06B189B0u /* (i32 enable): instant FP/TP preserving TP zoom */
#define G6_NAT_IS_FIRST_PERSON          0x06B1D160u /* () -> bool */
#define G6_NAT_FORCE_FIRST_PERSON       0x06B1BD30u /* (i32 enable, f32 param) */
#define G6_NAT_SHAKE_GAMEPLAY_CAM       0x06B1A130u /* (u32 shakeJoaatHash, f32 amplitude) */
#define G6_NAT_SHAKE_SCRIPT_CAM         0x06B1AAC0u /* (u32 shakeJoaatHash, f32 amplitude) */
#define G6_NAT_SET_PAD_SHAKE            0x06C2F3B0u /* (i32 padIdx=0, i32 durMs, i32 freq 0..256) */

/* Waypoint & RAGE 9 Blips (RDR2-style styleHash + modifiers) */
#define G6_NAT_IS_WAYPOINT_ACTIVE       0x06D15650u /* () -> bool */
#define G6_NAT_GET_WAYPOINT_COORDS      0x06D16CB0u /* () -> vec16 (16B) */
#define G6_NAT_GET_BLIP_COORDS          0x06D147A0u /* (i32 blipHandle) -> vec16 (16B) */
#define G6_NAT_SET_NEW_WAYPOINT         0x06D165A0u /* (f32 x, f32 y, f32 z, u16 unk) */
#define G6_NAT_CLEAR_WAYPOINT           0x06D14C30u /* () */
#define G6_NAT_BLIP_ADD_FOR_COORDS      0x06D12F00u /* (u32 styleHash @ +0, vec16 pos @ +8) -> i32 blip */
#define G6_NAT_BLIP_ADD_FOR_ENTITY      0x06D13090u /* (u32 styleHash @ +0, handle16 ent @ +8, ...) -> i32 blip */
#define G6_NAT_BLIP_ADD_FOR_RADIUS      0x06D14060u /* (u32 styleHash @ +0, vec16 pos @ +8, f32 rad, i32) -> i32 blip */
#define G6_NAT_REMOVE_BLIP              0x06D13D60u /* (i32 *blipHandlePtr) — removes & zeros *ptr */
#define G6_NAT_DOES_BLIP_EXIST          0x06D14620u /* (i32 blipHandle) -> bool */
#define G6_NAT_SET_BLIP_COORDS          0x06D14D10u /* (i32 blipHandle, vec16 pos) -> bool */
#define G6_NAT_SET_BLIP_SPRITE          0x06D14A60u /* (i32 blipHandle, u32 spriteHash, i32 flag) */
#define G6_NAT_BLIP_ADD_MODIFIER        0x06D12B60u /* (i32 blipHandle, u32 modHash) -> bool (colour/route/flash) */
#define G6_NAT_BLIP_REMOVE_MODIFIER     0x06D14250u /* (i32 blipHandle, u32 modHash: 0=all) -> bool */
#define G6_NAT_SET_BLIP_SCALE           0x06D15090u /* (i32 blipHandle, f32 scale) -> bool */
#define G6_NAT_SET_BLIP_NAME            0x06D179B0u /* (i32 blipHandle, const char *str) */
#define G6_NAT_GET_BLIP_FROM_ENTITY     0x06D13F70u /* (handle16 ent, i32 flag) -> i32 blip */

/* World Time, Clock, Slow-Mo & Weather */
#define G6_NAT_SET_TIME_SCALE           0x06BC4840u /* (f32 scale): e.g. 0.35f slow-mo, 1.0f normal */
#define G6_NAT_GET_TIME_SCALE           0x06BCA740u /* () -> f32 */
#define G6_NAT_GET_GAME_TIMER           0x06BCA550u /* () -> i32 non-scaled ms */
#define G6_NAT_GET_FRAME_TIME           0x06BC4550u /* () -> f32 seconds */
#define G6_NAT_GET_FRAME_COUNT          0x06BC4A40u /* () -> i32 */
#define G6_NAT_SET_CLOCK_TIME           0x06B144D0u /* (i32 h, i32 m, i32 s, i32 bTransition=0) — instant */
#define G6_NAT_ADVANCE_CLOCK_TIME_TO    0x06B14F50u /* (i32 h, i32 m, i32 s) — advances day if earlier */
#define G6_NAT_ADD_TO_CLOCK_TIME        0x06B148F0u /* (i32 h, i32 m, i32 s) */
#define G6_NAT_SET_CLOCK_DATE           0x06B14350u /* (i32 day 1..31, i32 month 0..11, i32 year) */
#define G6_NAT_GET_CLOCK_MONTH          0x06B14850u /* () -> i32 */
#define G6_NAT_GET_CLOCK_HOURS          0x06B14800u /* () -> i32 */
#define G6_NAT_GET_CLOCK_MINUTES        0x06B14E10u /* () -> i32 */
#define G6_NAT_GET_CLOCK_SECONDS        0x06B14E60u /* () -> i32 */
#define G6_NAT_IS_CLOCK_PAUSED          0x06B148A0u /* () -> bool */
#define G6_NAT_SET_WEATHER_TYPE         0x06BC52E0u /* (u32 hash, i32 p1, p2, bTrans, f32 time, i32 p5, p6) */
#define G6_NAT_SET_WEATHER_OVERTIME     0x06BCE180u /* (u32 hash, f32 time, f32 p2) */
#define G6_NAT_SET_WEATHER_TRANSITION   0x06BC57E0u /* (u32 h1, u32 h2, f32 interp, i32 enabled) */
#define G6_NAT_GET_PREV_WEATHER_HASH    0x06BC7F00u /* () -> u32 */
#define G6_NAT_GET_NEXT_WEATHER_HASH    0x06BC7EA0u /* () -> u32 */

/* Audio, Speech & UI Toasts */
#define G6_NAT_AMBIENT_SPEECH           0x06ACC610u /* (handle16 ped, g6_speech_params_t*) */
#define G6_NAT_UI_TOAST0_POST           0x06D53640u
#define G6_NAT_UI_TOAST1_POST           0x06D53A10u /* Recommended OEM Header+Subheader (ch=1) */
#define G6_NAT_UI_TOAST2_POST           0x06D54C10u
#define G6_NAT_UI_TOAST3_POST           0x06D54760u /* Help banner (ch=3) */
#define G6_NAT_UI_TOAST_CLEAR_CH        0x06D52620u /* (i32 channel) */
#define G6_NAT_UI_TOAST_DISMISS_H       0x06D52730u /* (i32 channel, u32 handle) */
#define G6_NAT_UI_TOAST_GET_STATE       0x06D52820u /* (i32 channel, u32 handle) -> i32 */

/* Verified Engine Globals */
#define G6_CLOCK_BASE_RVA               0x0DCEC6D0u /* CClock: dow, day, month, year, hour, min, sec, ms */
#define G6_WANTED_SCORE_RVA             0x0CB25DE0u /* int32_t current wanted score */
#define G6_WANTED_STARS_RVA             0x0CB25DE4u /* int32_t current wanted stars (0..6) */
#define G6_TIMESCALE_EFF_RVA            0x0ABAB478u /* float effective time scale */
#define G6_TIMESCALE_CAM_RVA            0x0ABAB480u /* float layer 0: camDirector crash/stunt cam slow-mo */
#define G6_TIMESCALE_SCR_RVA            0x0ABAB484u /* float layer 1: script time scale layer (SET_TIME_SCALE / Bullet Time) */
#define G6_TIMESCALE_WHEEL_RVA          0x0ABAB488u /* float layer 2: weapon/radio wheel 0.10x slow-mo */
#define G6_TIMESCALE_ABILITY_RVA        0x0ABAB48Cu /* float layer 3: CPlayerSpecialAbilityComponent (Focus / Special Ability slots 0 & 1) */
#define G6_TIMESCALE_FOCUS_RVA          0x0ABAB490u /* float layer 4: CPlayerInfo+0x5f0 Focus / Scan ability slow-mo */
#define G6_TIMESCALE_CRASH_RVA          G6_TIMESCALE_ABILITY_RVA /* legacy alias for layer 3 (0x0ABAB48C) */
#define G6_TIMESCALE_DEATH_RVA          G6_TIMESCALE_FOCUS_RVA   /* legacy alias for layer 4 (0x0ABAB490) */
#define G6_TIMESCALE_EVENT_RVA          0x0ABAB494u /* float layer 5: stunt jump / timed event slow-mo ([0x0C31E808]) */
#define G6_TIMESCALE_HITCH_RVA          0x0ABAB498u /* float layer 6: crash / impact / anim-clip 0.20x auto-slow-mo */
#define G6_TIMESCALE_MAX_MODE_RVA       0x0E7586B8u /* int32_t: 0 = min(layers), !=0 = max(layers) */
#define G6_WEATHER_COUNT_RVA            0x0D796A00u /* uint32_t CWeather::ms_NumWeatherTypes */
#define G6_WEATHER_TYPES_RVA            0x0D796A38u /* void* CWeather::ms_WeatherTypes (stride 0x38) */
#define G6_PAD_SMALL_MOTOR_OFF          0x0490u     /* CPad+0x490: float [0..1] small rumble (per-frame) */
#define G6_PAD_LARGE_MOTOR_OFF          0x0494u     /* CPad+0x494: float [0..1] large rumble (per-frame) */

/* Verified Frontend Audio Hashes (for api->play_sound_fe(hash, soundset)) */
#define G6_SND_MENU_NAV                 0x229093E8u /* FRONTEND_MENU_SOUNDS: crisp nav click */
#define G6_SND_MENU_ENTER               0xB18082D7u /* FRONTEND_MENU_SOUNDS: ENTER confirm */
#define G6_SND_MENU_CLOSE               0x70C0EB35u /* FRONTEND_MENU_SOUNDS: close/back */
#define G6_SND_SNAP                     0x8D54393Fu /* FRONTEND_MENU_SOUNDS: crisp snap */
#define G6_SND_WHOOSH                   0xC8FFEA2Fu /* PLAYER_SWITCH_CUSTOM_SOUNDSET: 1st_Person_Transition */
#define G6_SND_PHONE_CLICK              0x8869C087u /* Phone_SoundSet_Default */
#define G6_SND_MAP_EXPAND_EXIT          0x51AC241Bu /* HUD_Map_Expand_Reveal_Sounds */

/* Verified Ambient Speech Hashes */
#define G6_SPEECH_PARAM_FORCE           0xF85DD899u /* SPEECH_PARAMS_FORCE */
#define G6_SPEECH_PARAM_STANDARD        0x3CA9FB81u /* SPEECH_PARAMS_STANDARD */
#define G6_SPEECH_PARAM_FORCE_FE        0x8CCE3B6Bu /* SPEECH_PARAMS_FORCE_FRONTEND */
#define G6_SPEECH_INSULT                0x04992367u /* INSULT */
#define G6_SPEECH_GREET                 0x3F3E7468u /* GREET */

/* Verified CUIAppMgr UI App Hashes */
#define G6_UIAPP_PAUSE_MENU             0x01C46AD2u
#define G6_UIAPP_MAP                    0x8646B488u
#define G6_UIAPP_HUD_QUICK_SELECT       0x2C790E9Cu
#define G6_UIAPP_SETTINGS_MENU          0x72417E17u
#define G6_UIAPP_SHOP_MENU              0x4CE02008u
#define G6_UIAPP_CELLPHONE              0xC44A10D7u
#define G6_UIAPP_CELLPHONE_CAMERA       0x85F484DEu

/* ==================== Verified RAGE 9 Structs ==================== */

typedef struct __attribute__((aligned(16))) {
    float x, y, z, w;
} g6_vec4_t;

typedef struct {
    uint64_t hdr;           /* +0x00 */
    uint32_t dict_hash;     /* +0x08 */
    uint32_t clip_hash;     /* +0x0C */
    float    start_phase;   /* +0x10 */
    float    rate;          /* +0x14 */
    float    weight;        /* +0x18 */
    uint32_t filter_hash;   /* +0x1C (0x6F0783F5 "player" dict) */
    float    blend_in;      /* +0x20 (SECONDS) */
    float    blend_out;     /* +0x24 (SECONDS) */
    int32_t  duration_ms;   /* +0x28 (-1 = full clip) */
    uint32_t pad_2c[3];     /* +0x2C..+0x37 */
    uint64_t anim_flags;    /* +0x38: bit0=LOOP, bit1=HOLD_LAST_FRAME */
    uint64_t task_flags;    /* +0x40: bit0=secondary upper-body slot */
    uint64_t anim_flags2;   /* +0x48 */
    float    aux_blend;     /* +0x50 */
    uint32_t pad_54;        /* +0x54 */
    float    init_pos[4];   /* +0x58..+0x67 */
    float    init_rot[4];   /* +0x68..+0x77 */
    uint32_t pad_78[4];     /* +0x78..+0x87 */
    uint8_t  is_clipset;    /* +0x88: 0 -> g_ClipDictionaryStore */
    uint8_t  pad_89[7];
} g6_scripted_anim_params_t;

typedef struct {
    gta6_handle_t ent1;     /* +0x00 */
    gta6_handle_t ent2;     /* +0x10 */
    int32_t  bone_idx;   uint32_t p0;
    float    pos[4];        /* +0x28 */
    float    rot[4];        /* +0x38 (RADIANS) */
    int32_t  soft_pin;   uint32_t p1;
    int32_t  collision;  uint32_t p2;
    int32_t  is_ped;     uint32_t p3;
    int32_t  fixed_rot;  uint32_t p4;
    int32_t  rot_order;  uint32_t p5;
} g6_attach_args_t;

typedef struct {
    uint64_t hdr;
    uint64_t speech_str_ptr;
    uint32_t speech_name_hash;
    uint32_t voice_name_hash;
    int32_t  variation;
    uint32_t speech_param_hash;
    uint32_t delay_ms;
    uint32_t preload;
    uint32_t flags;
    uint32_t listener_u32[4];
    uint8_t  tail[0x14];
} g6_speech_params_t;

/* ==================== Ergonomic Inline Wrappers for Plugins ==================== */

static inline gta6_handle_t g6_player_ped_id(const gta6_api_t *api) {
    gta6_handle_t h = { 0, 0 };
    uint64_t dummy = 0;
    api->nat_out(G6_NAT_PLAYER_PED_ID, &dummy, &h);
    return h;
}

static inline g6_vec4_t g6_get_entity_coords(const gta6_api_t *api, gta6_handle_t ent, int32_t alive) {
    struct { gta6_handle_t e; uint64_t f; } args = { ent, (uint64_t)(uint32_t)alive };
    g6_vec4_t out = { 0, 0, 0, 0 };
    api->nat_out(G6_NAT_GET_ENTITY_COORDS, &args, &out);
    return out;
}

static inline void g6_set_entity_coords(const gta6_api_t *api, gta6_handle_t ent, float x, float y, float z) {
    struct {
        gta6_handle_t e;
        float pos[4];
        uint64_t fa, fb, fc, fd, f_veh;
    } args = { ent, { x, y, z, 0.0f }, 0, 0, 0, 0, 0 };
    api->nat(G6_NAT_SET_ENTITY_COORDS, &args);
}

static inline int g6_get_ground_z(const gta6_api_t *api, float x, float y, float z, float *out_z) {
    g6_vec4_t norm = { 0, 0, 0, 0 };
    struct { float pos[4]; float *pz; g6_vec4_t *pn; } args = { { x, y, z, 0.0f }, out_z, &norm };
    return (int)(api->nat(G6_NAT_GET_GROUND_Z, &args) & 1u);
}

static inline int32_t g6_get_entity_health(const gta6_api_t *api, gta6_handle_t ent) {
    return (int32_t)api->nat(G6_NAT_GET_ENTITY_HEALTH, &ent);
}

static inline int32_t g6_get_entity_max_health(const gta6_api_t *api, gta6_handle_t ent) {
    return (int32_t)api->nat(G6_NAT_GET_ENTITY_MAX_HEALTH, &ent);
}

static inline void g6_set_entity_health(const gta6_api_t *api, gta6_handle_t ent, int32_t health) {
    struct {
        gta6_handle_t e;
        int32_t hp; uint32_t p0;
        gta6_handle_t instigator;
        uint64_t p3, p4;
    } args = { ent, health, 0, { 0, 0 }, 0, 0 };
    api->nat(G6_NAT_SET_ENTITY_HEALTH, &args);
}

static inline void g6_set_wanted_level(const gta6_api_t *api, int32_t stars) {
    api->nat1(G6_NAT_SET_WANTED_LEVEL, (uint64_t)(uint32_t)stars);
}

static inline int32_t g6_get_wanted_level(const gta6_api_t *api) {
    uint64_t dummy = 0;
    return (int32_t)api->nat(G6_NAT_GET_WANTED_LEVEL, &dummy);
}

static inline gta6_handle_t g6_get_vehicle_ped_is_in(const gta6_api_t *api, gta6_handle_t ped, int32_t include_last) {
    struct { gta6_handle_t p; uint64_t inc; } args = { ped, (uint64_t)(uint32_t)include_last };
    gta6_handle_t veh = { 0, 0 };
    api->nat_out(G6_NAT_GET_VEHICLE_PED_IS_IN, &args, &veh);
    return veh;
}

static inline gta6_handle_t g6_get_vehicle_ped_is_using(const gta6_api_t *api, gta6_handle_t ped) {
    gta6_handle_t veh = { 0, 0 };
    api->nat_out(G6_NAT_GET_VEHICLE_PED_USING, &ped, &veh);
    return veh;
}

static inline gta6_handle_t g6_get_vehicle_ped_is_entering(const gta6_api_t *api, gta6_handle_t ped) {
    gta6_handle_t veh = { 0, 0 };
    api->nat_out(G6_NAT_GET_VEHICLE_PED_ENTERING, &ped, &veh);
    return veh;
}

static inline float g6_get_entity_height_above_ground(const gta6_api_t *api, gta6_handle_t ent) {
    /* 0x06B6CD60 reads a 32-bit mode flag at args+0x10 (24 bytes total); pass 0 for ground height. */
    struct { gta6_handle_t e; uint64_t flag; } args = { ent, 0ULL };
    uint64_t ret = api->nat(G6_NAT_GET_ENTITY_HEIGHT_GND, &args);
    uint32_t bits = (uint32_t)ret;
    float out = 0.0f;
    __builtin_memcpy(&out, &bits, sizeof(out));
    return out;
}

static inline void g6_set_vehicle_forward_speed(const gta6_api_t *api, gta6_handle_t veh, float speed) {
    struct { gta6_handle_t v; float spd; uint32_t p0; uint64_t flag; } args = { veh, speed, 0, 0 };
    api->nat(G6_NAT_SET_VEHICLE_FWD_SPEED, &args);
}

static inline void g6_fix_vehicle_deformation(const gta6_api_t *api, gta6_handle_t veh) {
    api->nat(G6_NAT_SET_VEHICLE_DEFORM_FIXED, &veh);
}

static inline int g6_is_waypoint_active(const gta6_api_t *api) {
    uint64_t dummy = 0;
    return (int)(api->nat(G6_NAT_IS_WAYPOINT_ACTIVE, &dummy) & 1u);
}

static inline g6_vec4_t g6_get_waypoint_coords(const gta6_api_t *api) {
    uint64_t dummy = 0;
    g6_vec4_t out = { 0, 0, 0, 0 };
    api->nat_out(G6_NAT_GET_WAYPOINT_COORDS, &dummy, &out);
    return out;
}

static inline void g6_set_entity_heading(const gta6_api_t *api, gta6_handle_t ent, float heading_rad) {
    struct { gta6_handle_t e; float h; uint32_t p0; } args = { ent, heading_rad, 0u };
    api->nat(G6_NAT_SET_ENTITY_HEADING, &args);
}

static inline void g6_set_entity_velocity(const gta6_api_t *api, gta6_handle_t ent, float vx, float vy, float vz) {
    struct { gta6_handle_t e; float v[4]; } args = { ent, { vx, vy, vz, 0.0f } };
    api->nat(G6_NAT_SET_ENTITY_VELOCITY, &args);
}

/* Apply a world- or local-space force/impulse to any physical entity (force_type: 1=velocity impulse).
 * Wakes sleeping Havok colliders (parked vehicles, props) and triggers ped physics/ragdoll.
 * Live-verified flag combo on PS5 FW 11.60: bone=0, is_dir_rel=0, ignore_up=0, is_mass_indep=1,
 * is_high_detail=0, scale_by_time=1. */
static inline void g6_apply_force_to_entity(const gta6_api_t *api, gta6_handle_t ent,
                                            int32_t force_type,
                                            float fx, float fy, float fz,
                                            float ox, float oy, float oz,
                                            int32_t bone, int is_dir_rel, int ignore_up,
                                            int is_mass_indep, int is_high_detail, int scale_by_time) {
    struct {
        gta6_handle_t e;
        uint64_t      ftype;
        float         f[4];
        float         off[4];
        uint64_t      bone_idx;
        uint64_t      rel;
        uint64_t      ign_up;
        uint64_t      mass_indep;
        uint64_t      high_detail;
        uint64_t      time_scale;
    } args = {
        ent, (uint64_t)(uint32_t)force_type,
        { fx, fy, fz, 0.0f }, { ox, oy, oz, 0.0f },
        (uint64_t)(uint32_t)bone, is_dir_rel ? 1ULL : 0ULL, ignore_up ? 1ULL : 0ULL,
        is_mass_indep ? 1ULL : 0ULL, is_high_detail ? 1ULL : 0ULL, scale_by_time ? 1ULL : 0ULL
    };
    api->nat(G6_NAT_APPLY_FORCE_TO_ENTITY, &args);
}

static inline int g6_is_entity_a_ped(const gta6_api_t *api, gta6_handle_t ent) {
    return (int)(api->nat(G6_NAT_IS_ENTITY_A_PED, &ent) & 1u);
}

static inline int g6_is_entity_a_vehicle(const gta6_api_t *api, gta6_handle_t ent) {
    return (int)(api->nat(G6_NAT_IS_ENTITY_A_VEHICLE, &ent) & 1u);
}

static inline void g6_set_new_waypoint(const gta6_api_t *api, float x, float y, float z) {
    /* Verified 0x06D165A0: 8-byte spaced scalar float args {x@+0, y@+8, z@+16, unk@+24} */
    struct {
        float x; uint32_t p0;
        float y; uint32_t p1;
        float z; uint32_t p2;
        uint64_t unk;
    } args = { x, 0u, y, 0u, z, 0u, 0ULL };
    api->nat(G6_NAT_SET_NEW_WAYPOINT, &args);
}

static inline void g6_clear_waypoint(const gta6_api_t *api) {
    uint64_t dummy = 0;
    api->nat(G6_NAT_CLEAR_WAYPOINT, &dummy);
}

static inline void g6_set_time_scale(const gta6_api_t *api, float scale) {
    uint32_t bits = 0u;
    __builtin_memcpy(&bits, &scale, sizeof(bits));
    api->nat1(G6_NAT_SET_TIME_SCALE, (uint64_t)bits);
}

static inline void g6_set_clock_time(const gta6_api_t *api, int32_t hour, int32_t minute, int32_t second) {
    uint64_t args[4] = {
        (uint64_t)(uint32_t)hour, (uint64_t)(uint32_t)minute,
        (uint64_t)(uint32_t)second, 0ULL /* bTransition = 0 (instant) */
    };
    api->nat(G6_NAT_SET_CLOCK_TIME, args);
}

static inline int32_t g6_get_clock_hours(const gta6_api_t *api) {
    uint64_t dummy = 0;
    return (int32_t)api->nat(G6_NAT_GET_CLOCK_HOURS, &dummy);
}

static inline int g6_is_first_person(const gta6_api_t *api) {
    uint64_t dummy = 0;
    return (int)(api->nat(G6_NAT_IS_FIRST_PERSON, &dummy) & 1u);
}

static inline void g6_set_first_person(const gta6_api_t *api, int enable) {
    api->nat1(G6_NAT_SET_FIRST_PERSON, enable ? 1u : 0u);
}

/* Native DualSense Haptic Rumble (freq: 0..256, duration in ms) */
static inline void g6_set_pad_shake(const gta6_api_t *api, int32_t duration_ms, int32_t freq) {
    uint64_t args[3] = { 0ULL, (uint64_t)(uint32_t)duration_ms, (uint64_t)(uint32_t)freq };
    api->nat(G6_NAT_SET_PAD_SHAKE, args);
}

/* Direct per-frame CPad motor write (intensity 0.0f..1.0f) */
static inline void g6_set_pad_rumble(const gta6_api_t *api, float small_motor, float large_motor) {
    uint8_t *pad0 = (uint8_t *)(api->eboot_base + G6_PAD0_RVA);
    *(volatile float *)(pad0 + G6_PAD_SMALL_MOTOR_OFF) = small_motor;
    *(volatile float *)(pad0 + G6_PAD_LARGE_MOTOR_OFF) = large_motor;
}

/* Direct Engine Vehicle Spawner — 0x06DDD370 (empty callback records).
 * Statically/harness-verified; not yet live-confirmed on PS5 hardware.
 * Coordinates require |x|, |y| < 32768 and |z| < 2700.
 * z <= -100.0f is ground-snapped by 0x06DD8AB5; 0x06DD8633 enforces a 101-vehicle cap.
 * int32_t fn(g6_spawn_vehicle_args_t *rdi, void *cb96 rsi, uint32_t *status rdx) -> req_id or -1.
 * Runs on the script thread (on_init/on_tick hold the script mutex 0x0E6B6F10).
 * NOTE: NEVER call native CREATE_VEHICLE (0x06D98BF0) directly with prom_arg1=0: it calls
 * 0x032db970 -> 0x032dc110 which null-derefs without an active RAGE script callback frame */
#define G6_FN_SPAWN_VEHICLE_RVA         0x06DDD370u

#define G6_VEH_ST_QUEUE_FULL            1u /* 0x06DD8390: spawning disabled or request queue full */
#define G6_VEH_ST_BAD_REQUEST           2u /* 0x06DD84F0: unknown model, OOB coords, or veh cap   */
#define G6_VEH_ST_NOT_A_VEHICLE         3u /* 0x06DD8650: archetype is not a vehicle              */
#define G6_VEH_ST_REJECTED              4u /* 0x01D7BFF0: Validate failed or request pool empty   */
#define G6_VEH_ST_QUEUED                5u /* accepted: streams model & spawns automatically      */
#define G6_VEH_REQ_INVALID              (-1)

typedef struct __attribute__((aligned(16))) {
    uint64_t model_hash;    /* +0x00: 64-bit MurmurHash3 vehicle archetype (flags +0x46/+0x47 == 0) */
    uint32_t var_hash;      /* +0x08: 0 = none */
    uint32_t pad0c;         /* +0x0C */
    uint64_t extra_arr_ptr; /* +0x10: NULL */
    uint32_t param_e0;      /* +0x18: 0 = default */
    uint32_t param_dc;      /* +0x1C: -> params+0xDC (engine default 0xFFFFFFFF) */
    float    pos[4];        /* +0x20: world x, y, z, 0; z <= -100.0f requests ground snap */
    float    heading_rad;   /* +0x30: RADIANS (overridden by rot[2] in 0x06DDD370) */
    float    f34;           /* +0x34 */
    uint8_t  flags[0x24];   /* +0x38..+0x5B; flags[4..7] (+0x3C) -> params+0x2DC (default -1) */
    uint32_t extra_count;   /* +0x5C */
    uint64_t extra_list;    /* +0x60 */
    uint8_t  pad68[0x28];   /* +0x68..+0x8F */
    float    rot[4];        /* +0x90: pitch, roll, yaw (RADIANS), unused */
    uint32_t script_id;     /* +0xA0: 0 = unowned */
    uint32_t seed;          /* +0xA4: 16-bit variation seed (params+0x69C) */
    float    fa8;           /* +0xA8 */
    uint32_t pad_ac;        /* +0xAC */
} g6_spawn_vehicle_args_t;

#ifndef __cplusplus
_Static_assert(sizeof(g6_spawn_vehicle_args_t) == 0xB0, "g6_spawn_vehicle_args_t size");
_Static_assert(__builtin_offsetof(g6_spawn_vehicle_args_t, rot) == 0x90, "rot offset");
_Static_assert(__builtin_offsetof(g6_spawn_vehicle_args_t, script_id) == 0xA0, "script_id offset");
#else
static_assert(sizeof(g6_spawn_vehicle_args_t) == 0xB0, "g6_spawn_vehicle_args_t size");
static_assert(__builtin_offsetof(g6_spawn_vehicle_args_t, rot) == 0x90, "rot offset");
static_assert(__builtin_offsetof(g6_spawn_vehicle_args_t, script_id) == 0xA0, "script_id offset");
#endif

/* Backward-compatible typedef alias for legacy struct name */
typedef g6_spawn_vehicle_args_t g6_create_vehicle_args_t;

/* Queue one vehicle via engine helper 0x06DDD370. Returns request id (or -1) and writes G6_VEH_ST_*. */
static inline int32_t g6_create_vehicle_raw(const gta6_api_t *api, uint64_t model_hash,
                                            float x, float y, float z, float heading_rad,
                                            uint32_t *out_status) {
    g6_spawn_vehicle_args_t args;
    uint8_t  cbs[96] __attribute__((aligned(32))); /* three empty 32-byte callbacks */
    uint32_t status = 0u;
    int32_t  req;
    api->memset_fn(&args, 0, sizeof(args));
    api->memset_fn(cbs, 0, sizeof(cbs));
    args.model_hash  = model_hash;
    args.param_dc    = 0xFFFFFFFFu;
    args.pos[0]      = x;
    args.pos[1]      = y;
    args.pos[2]      = z;
    args.heading_rad = heading_rad;
    args.rot[2]      = heading_rad;
    args.flags[4]    = 0xFFu; /* +0x3C..+0x3F = -1 */
    args.flags[5]    = 0xFFu;
    args.flags[6]    = 0xFFu;
    args.flags[7]    = 0xFFu;
    args.seed        = (api->game_frame() * 0x9E3779B1u) >> 16;
    req = ((int32_t (*)(g6_spawn_vehicle_args_t *, void *, uint32_t *))
           (api->eboot_base + (uint64_t)G6_FN_SPAWN_VEHICLE_RVA))(&args, cbs, &status);
    if (out_status) *out_status = status;
    return (status == G6_VEH_ST_QUEUED) ? req : G6_VEH_REQ_INVALID;
}

/* Source-compatible wrapper: returns request id as u64, 0xFFFFFFFF on failure. */
static inline uint64_t g6_create_vehicle(const gta6_api_t *api, uint64_t model_hash,
                                         float x, float y, float z, float heading_rad) {
    return (uint64_t)(uint32_t)g6_create_vehicle_raw(api, model_hash, x, y, z, heading_rad, (uint32_t *)0);
}

static inline void g6_set_vehicle_engine_on(const gta6_api_t *api, gta6_handle_t veh,
                                            int on, int instant, int disable_autostart) {
    struct { gta6_handle_t v; uint64_t on, inst, dis; } args = {
        veh, on ? 1u : 0u, instant ? 1u : 0u, disable_autostart ? 1u : 0u
    };
    api->nat(G6_NAT_SET_VEHICLE_ENGINE_ON, &args);
}

static inline float g6_get_entity_heading(const gta6_api_t *api, gta6_handle_t ent) {
    union { uint64_t u; float f; } r = { api->nat(G6_NAT_GET_ENTITY_HEADING, &ent) };
    return r.f;
}

static inline g6_vec4_t g6_get_entity_forward_vec(const gta6_api_t *api, gta6_handle_t ent) {
    g6_vec4_t out = { 0, 0, 0, 0 };
    api->nat_out(G6_NAT_GET_ENTITY_FWD_VEC, &ent, &out);
    return out;
}

static inline void g6_set_infinite_ammo_clip(const gta6_api_t *api, gta6_handle_t ped, int enable) {
    struct { gta6_handle_t p; uint64_t on; } args = { ped, enable ? 1u : 0u };
    api->nat(G6_NAT_SET_INFINITE_AMMO_CLIP, &args);
}

static inline void g6_set_infinite_ammo(const gta6_api_t *api, gta6_handle_t ped, int enable) {
    struct { gta6_handle_t p; uint64_t on; } args = { ped, enable ? 1u : 0u };
    api->nat(G6_NAT_SET_INFINITE_AMMO, &args);
}

/* Live CWeather table helpers (read every active weather hash straight from memory) */
static inline uint32_t g6_get_weather_count(const gta6_api_t *api) {
    return *(const volatile uint32_t *)(api->eboot_base + G6_WEATHER_COUNT_RVA);
}

static inline uint32_t g6_get_weather_hash_at(const gta6_api_t *api, uint32_t idx) {
    uint32_t n = g6_get_weather_count(api);
    if (n == 0u || idx >= n) return 0u;
    uint64_t tbl = *(const volatile uint64_t *)(api->eboot_base + G6_WEATHER_TYPES_RVA);
    if (tbl < 0x400000ULL) return 0u;
    return *(const volatile uint32_t *)(tbl + (uint64_t)idx * 0x38ULL);
}

static inline void g6_set_weather_type(const gta6_api_t *api, uint32_t weather_hash,
                                       int transition, float transition_sec) {
    struct {
        uint64_t hash, p1, p2, btrans;
        float tsec; uint32_t p4;
        uint64_t p5, p6;
    } args = { weather_hash, 0, 0, 0, transition_sec, 0, 0, 0 };
    /* Immediate writes update indices at 0x0D796D10/14/4C. All-zero flags do nothing. */
    int immediate = !transition || transition_sec <= 0.0f;
    args.p1 = args.p2 = immediate ? 1u : 0u;
    args.btrans = immediate ? 0u : 1u;
    api->nat(G6_NAT_SET_WEATHER_TYPE, &args);
}

/* NPC Targeting & AI Tasks (L2 target — GET_INTERACT_TARGET is vehicles-only) */
static inline gta6_handle_t g6_get_focused_target(const gta6_api_t *api) {
    gta6_handle_t th = { 0, 0 };
    uint64_t d2[2] = { 0, 0 };
    api->nat_out(G6_NAT_GET_TARGET_ENT, d2, &th);
    return th;
}

static inline void g6_clear_ped_tasks(const gta6_api_t *api, gta6_handle_t ped) {
    api->nat(G6_NAT_CLEAR_PED_TASKS, &ped);
}

static inline void g6_task_hands_up(const gta6_api_t *api, gta6_handle_t ped,
                                    int32_t dur_ms, gta6_handle_t face_ped) {
    if (ped.lo == 0 && ped.hi == 0) return;
    struct {
        gta6_handle_t p;
        uint64_t dur;
        gta6_handle_t fp;
        uint64_t tface, flags;
    } args = { ped, (uint64_t)(uint32_t)dur_ms, face_ped, (uint64_t)(uint32_t)dur_ms, 0 };
    api->nat(G6_NAT_TASK_HANDS_UP, &args);
}

static inline void g6_task_turn_to_face(const gta6_api_t *api, gta6_handle_t ped,
                                        gta6_handle_t target, int32_t dur_ms) {
    if (ped.lo == 0 && ped.hi == 0) return;
    struct { gta6_handle_t p, t; uint64_t dur; } args = { ped, target, (uint64_t)(uint32_t)dur_ms };
    api->nat(G6_NAT_TASK_TURN_TO_FACE_ENT, &args);
}

static inline void g6_task_look_at_entity(const gta6_api_t *api, gta6_handle_t ped,
                                          gta6_handle_t target, int32_t dur_ms) {
    if (ped.lo == 0 && ped.hi == 0) return;
    struct { gta6_handle_t p, t; uint64_t dur, flags, prio; } args = {
        ped, target, (uint64_t)(uint32_t)dur_ms, 0, 2
    };
    api->nat(G6_NAT_TASK_LOOK_AT_ENTITY, &args);
}

static inline void g6_task_smart_flee_coord(const gta6_api_t *api, gta6_handle_t ped,
                                            float x, float y, float z, float safe_dist, int32_t dur_ms) {
    if (ped.lo == 0 && ped.hi == 0) return;
    struct {
        gta6_handle_t p;
        float pos[4];
        float dist; uint32_t p0;
        uint64_t ms, pav, upd, f1, f2;
    } args = { ped, { x, y, z, 0.0f }, safe_dist, 0, (uint64_t)(uint32_t)dur_ms, 1, 0, 0, 0 };
    api->nat(G6_NAT_TASK_SMART_FLEE_COORD, &args);
}

static inline void g6_task_combat_ped(const gta6_api_t *api, gta6_handle_t ped, gta6_handle_t target) {
    if (ped.lo == 0 && ped.hi == 0) return;
    struct { gta6_handle_t p, t; uint64_t tail[4]; } args = { ped, target, { 0, 16, 0xFFFFFFFFULL, 0 } };
    api->nat(G6_NAT_TASK_COMBAT_PED, &args);
}

/* ==================== Newly Verified Ped Spawner, Models, Anims, Flags & Blips ==================== */

/* Direct engine CPedFactory::EnqueueCreatePed args (0xA0 B, align 16; verified @ 0x06C78C90).
 * Bypasses CREATE_PED (0x06CE3DC0)'s script-promise crash identically to g6_create_vehicle_raw(). */
typedef struct __attribute__((aligned(16))) {
    uint64_t model_hash;      /* +0x00: 64-bit MurmurHash3 ped archetype */
    uint64_t pad08;           /* +0x08: 0 */
    float    pos[4];          /* +0x10: {x, y, z, 0}; z <= -100.0f ground-snaps */
    float    heading_rad;     /* +0x20: RADIANS */
    uint8_t  mission_entity;  /* +0x24 */
    uint8_t  script_host;     /* +0x25 */
    uint8_t  meta[0x2A];      /* +0x26..+0x4F: zero-init */
    uint32_t item_count;      /* +0x50: 0 */
    uint32_t items[16];       /* +0x54..+0x93: 0 */
    uint32_t tail[3];         /* +0x94..+0x9F: 0 */
} g6_spawn_ped_args_t;

#ifdef __cplusplus
static_assert(sizeof(g6_spawn_ped_args_t) == 0xA0u, "g6_spawn_ped_args_t size mismatch");
#else
_Static_assert(sizeof(g6_spawn_ped_args_t) == 0xA0u, "g6_spawn_ped_args_t size mismatch");
#endif

/* Queue an async ped spawn directly via 0x06C78C90 (NO script promise). Call from on_tick().
 * *out_status: 1=QUEUE_FULL, 2=NO_ACTIVE_SCRIPT, 3=REJECTED, 4=BAD_MODEL_OR_COORDS, 5=QUEUED. */
static inline int32_t g6_create_ped_raw(const gta6_api_t *api, uint64_t model_hash,
                                        float x, float y, float z, float heading_rad,
                                        uint32_t *out_status) {
    g6_spawn_ped_args_t args;
    uint8_t cbs[96] __attribute__((aligned(32)));
    api->memset_fn(&args, 0, sizeof(args));
    api->memset_fn(cbs, 0, sizeof(cbs));
    args.model_hash     = model_hash;
    args.pos[0]         = x;
    args.pos[1]         = y;
    args.pos[2]         = z;
    args.heading_rad    = heading_rad;
    args.mission_entity = 1u;
    args.script_host    = 1u;
    uint32_t st = 0u;
    typedef int32_t (*spawn_ped_fn_t)(g6_spawn_ped_args_t *, void *, uint32_t *);
    int32_t rc = ((spawn_ped_fn_t)(uintptr_t)(api->eboot_base + G6_FN_SPAWN_PED_RVA))(&args, cbs, &st);
    if (out_status) *out_status = st;
    return rc;
}

static inline uint64_t g6_create_ped(const gta6_api_t *api, uint64_t model_hash,
                                     float x, float y, float z, float heading_rad) {
    return (uint64_t)(uint32_t)g6_create_ped_raw(api, model_hash, x, y, z, heading_rad, (uint32_t *)0);
}

/* Streaming & Model Queries */
static inline void g6_request_model(const gta6_api_t *api, uint64_t model_hash) {
    api->nat1(G6_NAT_REQUEST_MODEL, model_hash);
}
static inline int g6_has_model_loaded(const gta6_api_t *api, uint64_t model_hash) {
    return (int)(api->nat1(G6_NAT_HAS_MODEL_LOADED, model_hash) & 1ULL);
}
static inline void g6_set_model_as_no_longer_needed(const gta6_api_t *api, uint64_t model_hash) {
    api->nat1(G6_NAT_SET_MODEL_NO_LONGER_NEED, model_hash);
}
static inline int g6_is_model_valid(const gta6_api_t *api, uint64_t model_hash) {
    return (int)(api->nat1(G6_NAT_IS_MODEL_VALID, model_hash) & 1ULL);
}
static inline int g6_is_model_a_vehicle(const gta6_api_t *api, uint64_t model_hash) {
    return (int)(api->nat1(G6_NAT_IS_MODEL_A_VEHICLE, model_hash) & 1ULL);
}
static inline int g6_is_model_a_ped(const gta6_api_t *api, uint64_t model_hash) {
    return (int)(api->nat1(G6_NAT_IS_MODEL_A_PED, model_hash) & 1ULL);
}

/* Animation Dicts, ClipSets & Scripted Animation Playback */
static inline void g6_request_anim_dict(const gta6_api_t *api, uint32_t dict_joaat) {
    api->nat1(G6_NAT_REQUEST_ANIM_DICT, (uint64_t)dict_joaat);
}
static inline int g6_has_anim_dict_loaded(const gta6_api_t *api, uint32_t dict_joaat) {
    return (int)(api->nat1(G6_NAT_HAS_ANIM_DICT_LOADED, (uint64_t)dict_joaat) & 1ULL);
}
static inline void g6_remove_anim_dict(const gta6_api_t *api, uint32_t dict_joaat) {
    api->nat1(G6_NAT_REMOVE_ANIM_DICT, (uint64_t)dict_joaat);
}
static inline int g6_does_anim_dict_exist(const gta6_api_t *api, uint32_t dict_joaat) {
    return (int)(api->nat1(G6_NAT_DOES_ANIM_DICT_EXIST, (uint64_t)dict_joaat) & 1ULL);
}
static inline void g6_request_clip_set(const gta6_api_t *api, uint32_t clipset_hash) {
    api->nat1(G6_NAT_REQUEST_CLIP_SET, (uint64_t)clipset_hash);
}
static inline int g6_has_clip_set_loaded(const gta6_api_t *api, uint32_t clipset_hash) {
    return (int)(api->nat1(G6_NAT_HAS_CLIP_SET_LOADED, (uint64_t)clipset_hash) & 1ULL);
}
static inline void g6_remove_clip_set(const gta6_api_t *api, uint32_t clipset_hash) {
    api->nat1(G6_NAT_REMOVE_CLIP_SET, (uint64_t)clipset_hash);
}
static inline void g6_task_scripted_anim(const gta6_api_t *api, gta6_handle_t ped,
                                         const g6_scripted_anim_params_t *params) {
    if ((ped.lo == 0ULL && ped.hi == 0ULL) || !params) return;
    struct { gta6_handle_t p; const g6_scripted_anim_params_t *par; } args = { ped, params };
    api->nat(G6_NAT_TASK_SCRIPTED_ANIM, &args);
}
static inline void g6_stop_anim_task(const gta6_api_t *api, gta6_handle_t ped,
                                     uint32_t dict_joaat, uint32_t clip_joaat, float blend_out_sec) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    struct { gta6_handle_t p; uint64_t d, c; float bo; uint32_t pad; } args = {
        ped, (uint64_t)dict_joaat, (uint64_t)clip_joaat, blend_out_sec, 0u
    };
    api->nat(G6_NAT_STOP_ANIM_TASK, &args);
}
static inline int g6_is_entity_playing_anim(const gta6_api_t *api, gta6_handle_t ent,
                                            uint32_t dict_joaat, uint32_t clip_joaat) {
    if (ent.lo == 0ULL && ent.hi == 0ULL) return 0;
    struct { gta6_handle_t e; uint64_t d, c, f; } args = { ent, dict_joaat, clip_joaat, 1ULL };
    return (int)(api->nat(G6_NAT_IS_ENTITY_PLAYING_ANIM, &args) & 1ULL);
}
static inline float g6_get_entity_anim_time(const gta6_api_t *api, gta6_handle_t ent,
                                            uint32_t dict_joaat, uint32_t clip_joaat) {
    if (ent.lo == 0ULL && ent.hi == 0ULL) return 0.0f;
    struct { gta6_handle_t e; uint64_t d, c, f; } args = { ent, dict_joaat, clip_joaat, 1ULL };
    union { uint64_t u; float f; } r = { api->nat(G6_NAT_GET_ENTITY_ANIM_TIME, &args) };
    return r.f;
}

/* Entity Lifecycle, God Mode & Flags */
static inline int g6_does_entity_exist(const gta6_api_t *api, gta6_handle_t ent) {
    if (ent.lo == 0ULL && ent.hi == 0ULL) return 0;
    return (int)(api->nat(G6_NAT_DOES_ENTITY_EXIST, &ent) & 1ULL);
}
static inline int g6_is_entity_dead(const gta6_api_t *api, gta6_handle_t ent) {
    if (ent.lo == 0ULL && ent.hi == 0ULL) return 1;
    return (int)(api->nat(G6_NAT_IS_ENTITY_DEAD, &ent) & 1ULL);
}
static inline uint64_t g6_get_entity_model(const gta6_api_t *api, gta6_handle_t ent) {
    if (ent.lo == 0ULL && ent.hi == 0ULL) return 0ULL;
    return api->nat(G6_NAT_GET_ENTITY_MODEL, &ent);
}
static inline void g6_set_entity_coords_no_offset(const gta6_api_t *api, gta6_handle_t ent,
                                                  float x, float y, float z) {
    struct { gta6_handle_t e; float pos[4]; uint64_t ax, ay, az; float p; uint32_t pad; } args = {
        ent, { x, y, z, 0.0f }, 0, 0, 0, 0.0f, 0
    };
    api->nat(G6_NAT_SET_ENTITY_COORDS_NO_OFF, &args);
}
static inline g6_vec4_t g6_get_offset_from_entity_in_world_coords(const gta6_api_t *api, gta6_handle_t ent,
                                                                  float ox, float oy, float oz) {
    struct { gta6_handle_t e; float off[4]; } args = { ent, { ox, oy, oz, 0.0f } };
    g6_vec4_t out = { 0, 0, 0, 0 };
    api->nat_out(G6_NAT_GET_OFFSET_WORLD_COORDS, &args, &out);
    return out;
}
static inline void g6_freeze_entity_position(const gta6_api_t *api, gta6_handle_t ent, int freeze) {
    struct { gta6_handle_t e; uint64_t f; } args = { ent, freeze ? 1ULL : 0ULL };
    api->nat(G6_NAT_FREEZE_ENTITY_POSITION, &args);
}
static inline void g6_set_entity_invincible(const gta6_api_t *api, gta6_handle_t ent, int invincible) {
    struct { gta6_handle_t e; uint64_t inv; } args = { ent, invincible ? 1ULL : 0ULL };
    api->nat(G6_NAT_SET_ENTITY_INVINCIBLE, &args);
}
static inline void g6_set_entity_can_be_damaged(const gta6_api_t *api, gta6_handle_t ent, int can_be_damaged) {
    struct { gta6_handle_t e; uint64_t dmg; } args = { ent, can_be_damaged ? 1ULL : 0ULL };
    api->nat(G6_NAT_SET_ENTITY_CAN_BE_DMG, &args);
}
static inline int g6_get_entity_can_be_damaged(const gta6_api_t *api, gta6_handle_t ent) {
    return (int)(api->nat(G6_NAT_GET_ENTITY_CAN_BE_DMG, &ent) & 1ULL);
}
static inline void g6_set_entity_visible(const gta6_api_t *api, gta6_handle_t ent, int visible) {
    struct { gta6_handle_t e; uint64_t vis; } args = { ent, visible ? 1ULL : 0ULL };
    api->nat(G6_NAT_SET_ENTITY_VISIBLE, &args);
}
static inline int g6_is_entity_visible(const gta6_api_t *api, gta6_handle_t ent) {
    return (int)(api->nat(G6_NAT_IS_ENTITY_VISIBLE, &ent) & 1ULL);
}
static inline void g6_set_entity_collision(const gta6_api_t *api, gta6_handle_t ent, int collision, int keep_phys) {
    struct { gta6_handle_t e; uint64_t col, keep; } args = { ent, collision ? 1ULL : 0ULL, keep_phys ? 1ULL : 0ULL };
    api->nat(G6_NAT_SET_ENTITY_COLLISION, &args);
}
static inline void g6_set_entity_alpha(const gta6_api_t *api, gta6_handle_t ent, int32_t alpha, int skin) {
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;
    struct { gta6_handle_t e; uint64_t a, s; } args = { ent, (uint64_t)(uint32_t)alpha, skin ? 1ULL : 0ULL };
    api->nat(G6_NAT_SET_ENTITY_ALPHA, &args);
}
static inline int32_t g6_get_entity_alpha(const gta6_api_t *api, gta6_handle_t ent) {
    return (int32_t)api->nat(G6_NAT_GET_ENTITY_ALPHA, &ent);
}
static inline void g6_reset_entity_alpha(const gta6_api_t *api, gta6_handle_t ent) {
    api->nat(G6_NAT_RESET_ENTITY_ALPHA, &ent);
}
static inline int g6_is_entity_attached(const gta6_api_t *api, gta6_handle_t ent) {
    return (int)(api->nat(G6_NAT_IS_ENTITY_ATTACHED, &ent) & 1ULL);
}
static inline void g6_detach_entity(const gta6_api_t *api, gta6_handle_t ent, int dynamic, int collision) {
    struct { gta6_handle_t e; uint64_t d, c; } args = { ent, dynamic ? 1ULL : 0ULL, collision ? 1ULL : 0ULL };
    api->nat(G6_NAT_DETACH_ENTITY, &args);
}
static inline void g6_delete_ped(const gta6_api_t *api, gta6_handle_t *ped_ptr) {
    if (!ped_ptr || (ped_ptr->lo == 0ULL && ped_ptr->hi == 0ULL)) return;
    api->nat1(G6_NAT_DELETE_PED, (uint64_t)(uintptr_t)ped_ptr);
}
static inline void g6_delete_vehicle(const gta6_api_t *api, gta6_handle_t *veh_ptr) {
    if (!veh_ptr || (veh_ptr->lo == 0ULL && veh_ptr->hi == 0ULL)) return;
    api->nat1(G6_NAT_DELETE_VEHICLE, (uint64_t)(uintptr_t)veh_ptr);
}
static inline void g6_delete_object(const gta6_api_t *api, gta6_handle_t *obj_ptr) {
    if (!obj_ptr || (obj_ptr->lo == 0ULL && obj_ptr->hi == 0ULL)) return;
    api->nat1(G6_NAT_DELETE_OBJECT, (uint64_t)(uintptr_t)obj_ptr);
}
static inline void g6_set_entity_as_no_longer_needed(const gta6_api_t *api, gta6_handle_t *ent_ptr) {
    if (!ent_ptr || (ent_ptr->lo == 0ULL && ent_ptr->hi == 0ULL)) return;
    api->nat1(G6_NAT_SET_ENT_NO_LONGER_NEED, (uint64_t)(uintptr_t)ent_ptr);
}

/* AI Tasks & Vehicle Seating */
static inline void g6_clear_ped_tasks_immediately(const gta6_api_t *api, gta6_handle_t ped) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    struct { gta6_handle_t p; uint64_t flag; } args = { ped, 0ULL };
    api->nat(G6_NAT_CLEAR_PED_TASKS_IMMED, &args);
}
static inline void g6_task_enter_vehicle(const gta6_api_t *api, gta6_handle_t ped, gta6_handle_t veh,
                                         int32_t timeout_ms, int32_t seat_idx, float speed, int32_t flags) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    struct {
        gta6_handle_t p, v;
        uint64_t to, seat;
        float spd; uint32_t pad;
        uint64_t fl;
    } args = {
        ped, veh, (uint64_t)(uint32_t)timeout_ms, (uint64_t)(uint32_t)seat_idx,
        speed, 0u, (uint64_t)(uint32_t)flags
    };
    api->nat(G6_NAT_TASK_ENTER_VEHICLE, &args);
}
static inline void g6_task_warp_ped_into_vehicle(const gta6_api_t *api, gta6_handle_t ped,
                                                 gta6_handle_t veh, int32_t seat_idx) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    struct { gta6_handle_t p, v; uint64_t seat; } args = { ped, veh, (uint64_t)(uint32_t)seat_idx };
    api->nat(G6_NAT_TASK_WARP_INTO_VEHICLE, &args);
}
static inline void g6_task_leave_any_vehicle(const gta6_api_t *api, gta6_handle_t ped,
                                             int32_t delay_ms, int32_t flags) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    struct { gta6_handle_t p; uint64_t d, f; } args = {
        ped, (uint64_t)(uint32_t)delay_ms, (uint64_t)(uint32_t)flags
    };
    api->nat(G6_NAT_TASK_LEAVE_ANY_VEHICLE, &args);
}
static inline void g6_task_wander_standard(const gta6_api_t *api, gta6_handle_t ped) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    api->nat(G6_NAT_TASK_WANDER_STANDARD, &ped);
}
static inline void g6_task_wander_in_area(const gta6_api_t *api, gta6_handle_t ped,
                                          float x, float y, float z, float radius,
                                          float min_wait, float max_wait, int32_t flags) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    if (max_wait < min_wait) max_wait = min_wait;
    struct {
        gta6_handle_t p;
        float pos[4];
        float rad; uint32_t p0;
        float mn;  uint32_t p1;
        float mx;  uint32_t p2;
        uint64_t fl;
    } args = { ped, { x, y, z, 0.0f }, radius, 0u, min_wait, 0u, max_wait, 0u, (uint64_t)(uint32_t)flags };
    api->nat(G6_NAT_TASK_WANDER_IN_AREA, &args);
}
static inline void g6_task_follow_nav_mesh_to_coord(const gta6_api_t *api, gta6_handle_t ped,
                                                    float x, float y, float z, int32_t nav_flags) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    struct { gta6_handle_t p; float pos[4]; uint64_t unused, fl; } args = {
        ped, { x, y, z, 0.0f }, 0ULL, (uint64_t)(uint32_t)nav_flags
    };
    api->nat(G6_NAT_TASK_FOLLOW_NAVMESH, &args);
}
static inline void g6_task_go_to_coord_any_means(const gta6_api_t *api, gta6_handle_t ped,
                                                 float x, float y, float z, float speed,
                                                 gta6_handle_t optional_veh, int32_t drive_flags,
                                                 float stop_range) {
    if (ped.lo == 0ULL && ped.hi == 0ULL) return;
    struct {
        gta6_handle_t p;
        float pos[4];
        float spd; uint32_t p0;
        gta6_handle_t veh;
        uint64_t unused, drv;
        float rng; uint32_t p1;
    } args = {
        ped, { x, y, z, 0.0f }, speed, 0u, optional_veh, 0ULL, (uint64_t)(uint32_t)drive_flags, stop_range, 0u
    };
    api->nat(G6_NAT_TASK_GO_TO_COORD_ANY, &args);
}

/* RAGE 9 Map Blips (RDR2-style: styleHash + BLIP_ADD_MODIFIER) */
static inline int32_t g6_blip_add_for_coords(const gta6_api_t *api, uint32_t style_hash,
                                             float x, float y, float z) {
    struct { uint64_t st; float pos[4]; } args = { (uint64_t)style_hash, { x, y, z, 0.0f } };
    return (int32_t)api->nat(G6_NAT_BLIP_ADD_FOR_COORDS, &args);
}
static inline int32_t g6_blip_add_for_entity(const gta6_api_t *api, uint32_t style_hash,
                                             gta6_handle_t ent) {
    struct {
        uint64_t st;
        gta6_handle_t e;
        uint64_t p2, p3;
        float off[4];
        uint64_t p5;
    } args = { (uint64_t)style_hash, ent, 0ULL, 0ULL, { 0.0f, 0.0f, 0.0f, 0.0f }, 0ULL };
    return (int32_t)api->nat(G6_NAT_BLIP_ADD_FOR_ENTITY, &args);
}
static inline int32_t g6_blip_add_for_radius(const gta6_api_t *api, uint32_t style_hash,
                                             float x, float y, float z, float radius) {
    struct { uint64_t st; float pos[4]; float rad; uint32_t p0; uint64_t unk; } args = {
        (uint64_t)style_hash, { x, y, z, 0.0f }, radius, 0u, 0ULL
    };
    return (int32_t)api->nat(G6_NAT_BLIP_ADD_FOR_RADIUS, &args);
}
static inline void g6_remove_blip(const gta6_api_t *api, int32_t *blip_ptr) {
    if (!blip_ptr || *blip_ptr == 0) return;
    api->nat1(G6_NAT_REMOVE_BLIP, (uint64_t)(uintptr_t)blip_ptr);
}
static inline int g6_does_blip_exist(const gta6_api_t *api, int32_t blip) {
    if (blip == 0) return 0;
    return (int)(api->nat1(G6_NAT_DOES_BLIP_EXIST, (uint64_t)(uint32_t)blip) & 1ULL);
}
static inline g6_vec4_t g6_get_blip_coords(const gta6_api_t *api, int32_t blip) {
    uint64_t a = (uint64_t)(uint32_t)blip;
    g6_vec4_t out = { 0, 0, 0, 0 };
    api->nat_out(G6_NAT_GET_BLIP_COORDS, &a, &out);
    return out;
}
static inline int g6_set_blip_coords(const gta6_api_t *api, int32_t blip, float x, float y, float z) {
    struct { uint64_t b; float pos[4]; } args = { (uint64_t)(uint32_t)blip, { x, y, z, 0.0f } };
    return (int)(api->nat(G6_NAT_SET_BLIP_COORDS, &args) & 1ULL);
}
static inline void g6_set_blip_sprite(const gta6_api_t *api, int32_t blip, uint32_t sprite_hash, int flag) {
    struct { uint64_t b, sp, fl; } args = { (uint64_t)(uint32_t)blip, (uint64_t)sprite_hash, flag ? 1ULL : 0ULL };
    api->nat(G6_NAT_SET_BLIP_SPRITE, &args);
}
static inline int g6_blip_add_modifier(const gta6_api_t *api, int32_t blip, uint32_t mod_hash) {
    struct { uint64_t b, m; } args = { (uint64_t)(uint32_t)blip, (uint64_t)mod_hash };
    return (int)(api->nat(G6_NAT_BLIP_ADD_MODIFIER, &args) & 1ULL);
}
static inline int g6_blip_remove_modifier(const gta6_api_t *api, int32_t blip, uint32_t mod_hash) {
    struct { uint64_t b, m; } args = { (uint64_t)(uint32_t)blip, (uint64_t)mod_hash };
    return (int)(api->nat(G6_NAT_BLIP_REMOVE_MODIFIER, &args) & 1ULL);
}
static inline int g6_set_blip_scale(const gta6_api_t *api, int32_t blip, float scale) {
    struct { uint64_t b; float s; uint32_t pad; } args = { (uint64_t)(uint32_t)blip, scale, 0u };
    return (int)(api->nat(G6_NAT_SET_BLIP_SCALE, &args) & 1ULL);
}
static inline void g6_set_blip_name(const gta6_api_t *api, int32_t blip, const char *label) {
    if (!label) return;
    struct { uint64_t b; const char *s; } args = { (uint64_t)(uint32_t)blip, label };
    api->nat(G6_NAT_SET_BLIP_NAME, &args);
}
static inline int32_t g6_get_blip_from_entity(const gta6_api_t *api, gta6_handle_t ent, int32_t flag) {
    struct { gta6_handle_t e; uint64_t f; } args = { ent, (uint64_t)(uint32_t)flag };
    return (int32_t)api->nat(G6_NAT_GET_BLIP_FROM_ENTITY, &args);
}

/* ============================================================================
 * 15 hashes dumped from CWeather::ms_WeatherTypes
 * ============================================================================ */
#define G6_WEATHER_HIGHPRESSURE     0xF5A87B65u /* [00] */
#define G6_WEATHER_SUNNY            0x614A1F91u /* [01] */
#define G6_WEATHER_MISTY            0x5974E8E5u /* [02] */
#define G6_WEATHER_FOG              0xD61BDE01u /* [03] */
#define G6_WEATHER_CLOUDS           0x30FDAF5Cu /* [04] */
#define G6_WEATHER_OVERCAST         0xBB898D2Du /* [05] */
#define G6_WEATHER_OVERCASTDARK     0x19D4F1D9u /* [06] */
#define G6_WEATHER_DRIZZLE          0x995C7F44u /* [07] */
#define G6_WEATHER_RAIN             0x54A69840u /* [08] */
#define G6_WEATHER_THUNDER          0xB677829Fu /* [09] */
#define G6_WEATHER_THUNDERSTORM     0x7C1C4A13u /* [10] */
#define G6_WEATHER_HURRICANE        0x320D0951u /* [11] */
#define G6_WEATHER_SHOWER           0xE72679D5u /* [12] */
#define G6_WEATHER_HAIL             0x75A9E268u /* [13] */
#define G6_WEATHER_SANDSTORM        0xB17F6111u /* [14] */
