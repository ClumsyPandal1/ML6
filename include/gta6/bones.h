/* SPDX-License-Identifier: MIT
 * ML6 SDK — Machine-Verified Human Skeleton Bones & Frame Filters
 * Target: GTA VI PS5 (PPSA38500 v01.002.001).
 *
 * SKEL_*, PH_* and IK_* hashes are lowercase JOAAT observed in eboot.bin
 * bone-lookup call sites (0x016f8430, 0x00d66a10, 0x01f78190, 0x00ba6f10).
 * FACIAL_ROOT/CHIN/NOSE are code-observed constants, not JOAAT of those strings.
 * All frame filters live in dictionary 0x6F0783F5 = joaat("player").
 */
#pragma once
#include <stdint.h>

/* ==================== Human Frame Filters (dict 0x6F0783F5 = "player") ==================== */
#define G6_FILTER_DICT_PLAYER               0x6F0783F5u
#define G6_FILTER_UPPER_FEATHERED           0x0FCDD409u /* UpperBodyFeathered_Filter (BOTH ARMS + walk) */
#define G6_FILTER_UPPER_NO_LARM             0x449D712Cu /* UpperBodyFeathered_NoLeftArm_Filter (RH + torso) */
#define G6_FILTER_UPPER_NO_RARM             0x7320B763u /* UpperBodyFeathered_NoRightArm_Filter (LH + torso) */
#define G6_FILTER_UPPER_RIGID               0x35B1D869u /* UpperBody_Filter */
#define G6_FILTER_BONEMASK_UPPERONLY        0xD89921AEu /* BONEMASK_UPPERONLY */
#define G6_FILTER_BONEMASK_ARMONLY_R        0xE0D61CDCu /* BONEMASK_ARMONLY_R */
#define G6_FILTER_BONEMASK_ARMONLY_L        0x67B52A94u /* BONEMASK_ARMONLY_L */
#define G6_FILTER_BONEMASK_BODYONLY         0x55675614u /* BONEMASK_BODYONLY */
#define G6_FILTER_BONEMASK_ALL              0x0540BB62u /* BONEMASK_ALL (unfiltered full-body) */
#define G6_FILTER_RARM_NO_SPINE             0x72BC0F25u /* RightArm_NoSpine_Filter */
#define G6_FILTER_LARM_NO_SPINE             0x154D00F2u /* LeftArm_NoSpine_Filter */
#define G6_FILTER_HEAD_AND_NECK             0x790D74A2u /* HeadAndNeckOnly_Filter */
#define G6_FILTER_LEGS_ONLY                 0xCF7C3B18u /* LegsOnly_Filter */
#define G6_FILTER_NO_MOVER                  0x30DFE311u /* NoMover_Filter */
#define G6_FILTER_ROOT                      0x16FCAAFAu /* Root_Filter */
#define G6_FILTER_NULL                      0x9746F072u /* Null_Filter */

/* ==================== Core Human Skeleton Bones (SKEL_*) ==================== */
#define G6_BONE_SKEL_ROOT                   0x6686685Cu
#define G6_BONE_SKEL_PELVIS                 0x8133DE19u
#define G6_BONE_SKEL_SPINE_ROOT             0x9E0FB7AFu
#define G6_BONE_SKEL_SPINE0                 0x41E5D6A1u
#define G6_BONE_SKEL_SPINE1                 0xE07293B0u
#define G6_BONE_SKEL_SPINE2                 0xF242374Fu
#define G6_BONE_SKEL_SPINE3                 0x2B3FA955u
#define G6_BONE_SKEL_SPINE4                 0xFA0CC6E4u
#define G6_BONE_SKEL_SPINE5                 0xA54D1D66u
#define G6_BONE_SKEL_SPINE6                 0xA78F21EAu
#define G6_BONE_SKEL_NECK0                  0x216B0232u
#define G6_BONE_SKEL_NECK1                  0x5F057D66u
#define G6_BONE_SKEL_NECK2                  0x4F97DE8Bu
#define G6_BONE_SKEL_HEAD                   0x34C53E77u
#define G6_BONE_SKEL_JAW                    0x6FFC153Cu

/* Arms & Hands (+X distal along fingers, +Y thumb/inward on RH, +Z palm/face) */
#define G6_BONE_SKEL_L_CLAVICLE             0xFB61FBB5u
#define G6_BONE_SKEL_L_UPPERARM             0x3363E579u
#define G6_BONE_SKEL_L_FOREARM              0x052EA8FAu
#define G6_BONE_SKEL_L_HAND                 0xA49BBD43u
#define G6_BONE_SKEL_R_CLAVICLE             0xB13045DCu
#define G6_BONE_SKEL_R_UPPERARM             0x0295D8F8u
#define G6_BONE_SKEL_R_FOREARM              0xB409B89Du
#define G6_BONE_SKEL_R_HAND                 0xB35ABA83u

/* Legs & Feet */
#define G6_BONE_SKEL_L_THIGH                0x3314F242u
#define G6_BONE_SKEL_L_CALF                 0xAF6F89C0u
#define G6_BONE_SKEL_L_FOOT                 0x3EC3BB37u
#define G6_BONE_SKEL_L_TOE0                 0x7E92B994u
#define G6_BONE_SKEL_L_TOE1                 0x52CA6204u
#define G6_BONE_SKEL_R_THIGH                0x364E7F26u
#define G6_BONE_SKEL_R_CALF                 0xD1BD2D01u
#define G6_BONE_SKEL_R_FOOT                 0xAFCE3373u
#define G6_BONE_SKEL_R_TOE0                 0xC5AE0503u
#define G6_BONE_SKEL_R_TOE1                 0x340061A6u

/* Prop Helpers (PH_*), IK (IK_*), & Facial (FACIAL_*) */
#define G6_BONE_PH_R_HAND                   0x81D2D8BEu
#define G6_BONE_PH_L_HAND                   0x3331F5D7u
#define G6_BONE_PH_R_FOOT                   0xB0CF01C3u
#define G6_BONE_PH_L_FOOT                   0xBAD1F873u
#define G6_BONE_PH_L_HEEL                   0x1E00DF18u
#define G6_BONE_PH_JAW                      0x541EFB7Du
#define G6_BONE_IK_R_HAND                   0x04666F78u
#define G6_BONE_IK_L_HAND                   0xB14F571Au
#define G6_BONE_IK_R_FOOT                   0x0E3E181Au
#define G6_BONE_IK_L_FOOT                   0x8801C767u
#define G6_BONE_FACIAL_ROOT                 0x54532D85u
#define G6_BONE_FACIAL_CHIN                 0x68B20CA6u
#define G6_BONE_FACIAL_NOSE                 0xC0AEAE8Fu
