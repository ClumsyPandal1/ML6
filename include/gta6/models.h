/* SPDX-License-Identifier: MIT
 * ML6 SDK — Curated GTA VI Model Hashes (PPSA38500 v01.002.001).
 *
 * 438 curated live-verified models (227 vehicles across 8 classes, 76 story peds,
 * 24 weapons/attachments, and 111 handheld & world props). Every hash below is
 * MurmurHash3-x64-128 (low-64, lowercase, seed 0) and 100% verified present in
 * GTA VI's live ArchetypeMap (database/live_hashes.txt).
 */
#pragma once
#include <stdint.h>

/* Cash, Luxury & Handheld (16) */
#define G6_PROP_CASH_PILE_POCKET_01A         0xefffd54f1d2716a5ULL /* prop_am_com_cash_pile_pocket_01a: 8.5x17.7x0.4cm thin fanned bills */
#define G6_PROP_CASH_PILE_POCKET_01B         0x87404901322ae615ULL /* prop_am_com_cash_pile_pocket_01b: pocket cash pile variant b */
#define G6_PROP_CASH_ROLL_POCKET_01A         0xc8ebed70abe6c7a3ULL /* prop_am_com_cash_roll_pocket_01a: rubber-banded pocket cash roll */
#define G6_PROP_CASH_ROLL_POCKET_01B         0x6e0051f4509277b7ULL /* prop_am_com_cash_roll_pocket_01b: pocket cash roll variant b */
#define G6_PROP_CASH_BUNDLE_01E              0x30310b5ae0cb1aa4ULL /* prop_am_com_cash_bundle_01e: 8.6x18.6x11.8cm fat cash brick */
#define G6_PROP_PLAYING_CARDS_02A            0x91faa89478ed7733ULL /* prop_am_playing_cards_02a: playing cards */
#define G6_PROP_PLAYING_CARDS_02B            0x5c6952a04d11ea11ULL /* prop_am_playing_cards_02b: playing cards alt b */
#define G6_PROP_PLAYING_CARDS_02C            0x4c9bc9e8a063c7deULL /* prop_am_playing_cards_02c: playing cards alt c */
#define G6_PROP_PED_RING_01A                 0x0cadce398684923aULL /* prop_am_ped_ring_01a: handheld ring */
#define G6_PROP_PED_DICE_01A                 0xc67087f83ae96bf0ULL /* prop_am_ped_dice_01a: handheld dice */
#define G6_PROP_PASSPORT_01A                 0xf51db312c2d8ce8cULL /* prop_am_passport_01a: passport */
#define G6_PROP_PED_NOTEPAD_01A              0xf4a287c2b19a9f0cULL /* prop_am_ped_notepad_01a: handheld notepad */
#define G6_PROP_PED_CLIPBOARD_01A            0x7ec637b34dc1171bULL /* prop_am_ped_clipboard_01a: handheld clipboard */
#define G6_PROP_PED_PEN_01A                  0x16db610bfb31634cULL /* prop_am_ped_pen_01a: handheld pen */
#define G6_PROP_PED_PHONE_STICK_01A          0x4cebda9831501158ULL /* prop_am_ped_phone_stick_01a: selfie stick */
#define G6_PROP_PED_SPRAY_01A                0xcf984cf6dd5da17bULL /* prop_am_ped_spray_01a: handheld spray can */

/* Drinks, Smokes & Food (29) */
#define G6_PROP_DRINK_CHAMPAGNE_01A          0xebe5cb2b869e8d5dULL /* prop_am_drink_champagne_01a: champagne bottle */
#define G6_PROP_GLASS_CHAMPAGNE_01A          0x3b200e17d685e073ULL /* prop_am_glass_champagne_01a: champagne flute */
#define G6_PROP_DRINK_WHISKEY_01A            0x343d1d6d56e6de92ULL /* prop_am_drink_whiskey_01a: whiskey bottle */
#define G6_PROP_DRINK_WINE_01A               0x36d7b1708a89aeefULL /* prop_am_drink_wine_01a: wine bottle */
#define G6_PROP_GLASS_WINE_01A               0xc9b79c39f214c95aULL /* prop_am_glass_wine_01a: wine glass */
#define G6_PROP_DRINK_COCKTAIL_01A           0xca486ceeac040b7dULL /* prop_am_drink_cocktail_01a: cocktail */
#define G6_PROP_DRINK_COFFEE_01A             0x177b1be66719949dULL /* prop_am_drink_coffee_01a: coffee drink */
#define G6_PROP_DRINK_SMOOTHIE_01A           0x0051d56338443191ULL /* prop_am_drink_smoothie_01a: smoothie */
#define G6_PROP_DRINK_SODA_03A               0xad23d94bd26b0216ULL /* prop_am_drink_soda_03a: soda */
#define G6_PROP_CUP_COFFEE_01E               0xd657a6adb7cae629ULL /* prop_am_cup_coffee_01e: coffee cup */
#define G6_PROP_CUP_MUG_01A                  0x626097dadf8aee2eULL /* prop_am_cup_mug_01a: mug */
#define G6_PROP_PED_MUG_01A                  0xeb6da21a41253043ULL /* prop_am_ped_mug_01a: handheld ped mug */
#define G6_PROP_KEG_01A                      0x88936e79c8e3f4e1ULL /* prop_am_keg_01a: beer keg */
#define G6_PROP_PED_CIGAR_01A                0xc3fd797a0fa6a16cULL /* prop_am_ped_cigar_01a: handheld cigar */
#define G6_PROP_CIGARETTE_01A                0x53442208cade38bcULL /* prop_am_cigarette_01a: cigarette */
#define G6_PROP_BLUNT_01A                    0x69439c8c64e86f64ULL /* prop_am_blunt_01a: handheld blunt */
#define G6_PROP_JOINT_01A                    0x954972cc61470de4ULL /* prop_am_joint_01a: handheld joint */
#define G6_PROP_JOINT_02A                    0x618337a2877c83afULL /* prop_am_joint_02a: joint alt */
#define G6_PROP_VAPE_02A                     0xe39523add46ab9cdULL /* prop_am_vape_02a: handheld vape */
#define G6_PROP_LIGHTER_01A                  0x3e4ed5ea980f14e1ULL /* prop_am_lighter_01a: lighter */
#define G6_PROP_ASHTRAY_01A                  0xe4f8e1b93cf4ef1eULL /* prop_am_ashtray_01a: ashtray */
#define G6_PROP_FOOD_BURGER_01A              0xc589caf3f7530589ULL /* prop_am_food_burger_01a: burger */
#define G6_PROP_FOOD_FRIES_01A               0xf0c36097e5caea1cULL /* prop_am_food_fries_01a: fries */
#define G6_PROP_FOOD_HOTDOG_01A              0xaad514b067bf18e0ULL /* prop_am_food_hotdog_01a: hotdog */
#define G6_PROP_FOOD_TRAY_01A                0x65ac8ea77390e090ULL /* prop_am_food_tray_01a: fast-food tray */
#define G6_PROP_FOOD_WAFFLE_01A              0xacc4ee18a3af6160ULL /* prop_am_food_waffle_01a: waffle */
#define G6_PROP_PED_SUSHI_01A                0x176d223e172de59dULL /* prop_am_ped_sushi_01a: handheld sushi */
#define G6_PROP_SANDWICH_01A                 0xada6cc3a105671abULL /* prop_am_sandwich_01a: sandwich */
#define G6_PROP_BBQ_01A                      0x58fd5140111d2e7cULL /* prop_am_bbq_01a: BBQ grill */

/* Phones, Tech, Cameras & Club/Audio (18) */
#define G6_PROP_SMARTPHONE_01A               0x27ff07a669b198f4ULL /* prop_am_smartphone_01a: smartphone */
#define G6_PROP_CELL_PHONE_01A               0xfb17b352b1f20cb8ULL /* prop_am_cell_phone_01a: cell phone */
#define G6_PROP_TABLET_01A                   0x159136a21a7045fcULL /* prop_am_tablet_01a: tablet */
#define G6_PROP_LAPTOP_01A                   0x5541c19936a3746bULL /* prop_am_laptop_01a: laptop */
#define G6_PROP_LAPTOP_BRIEFCASE_01A         0x2dee126d1e438d8fULL /* prop_am_laptop_briefcase_01a: hacking/heist laptop briefcase */
#define G6_PROP_MICROPHONE_01A               0x657af699263786abULL /* prop_am_microphone_01a: microphone */
#define G6_PROP_MEGAPHONE_01A                0xa427e23985ad0e32ULL /* prop_am_megaphone_01a: megaphone */
#define G6_PROP_HEADPHONES_01A               0xdd8624a4b2c57d41ULL /* prop_am_headphones_01a: headphones */
#define G6_PROP_RADIO_01A                    0xcfb4ad68c80e22a4ULL /* prop_am_radio_01a: radio */
#define G6_PROP_SPEAKER_01A                  0xf77aadbd2c6b1792ULL /* prop_am_speaker_01a: speaker */
#define G6_PROP_DJ_DESK_01A                  0x32908ef15d022ed9ULL /* prop_am_dj_desk_01a: club DJ desk */
#define G6_PROP_JUKEBOX_01A                  0xc6bd7f71eabb3f0aULL /* prop_am_jukebox_01a: jukebox */
#define G6_PROP_TV_01A                       0x7b6178e02aee5083ULL /* prop_am_tv_01a: television */
#define G6_PROP_CCTV_CAMERA_01A              0x0dbb54b0e7cb4895ULL /* prop_am_cctv_camera_01a: CCTV security camera */
#define G6_PROP_CCTV_MONITOR_01A             0xa62afebc10f032c0ULL /* prop_am_cctv_monitor_01a: CCTV monitor */
#define G6_PROP_KEYPAD_01A                   0xb7cf00aa35c2846cULL /* prop_am_keypad_01a: security keypad */
#define G6_PROP_ATM_03A                      0xec5fcef29edfcc56ULL /* prop_am_atm_03a: ATM machine */
#define G6_PROP_SERVER_01A                   0x0e1ce2a605967815ULL /* prop_am_server_01a: server rack */

/* Bags, Heist, Crime & Tactical Props (15) */
#define G6_PROP_BAG_BRIEFCASE_01A            0x273074fb26418a13ULL /* prop_am_bag_briefcase_01a: briefcase */
#define G6_PROP_BAG_CLUTCH_01A               0xff6490e111c58072ULL /* prop_am_bag_clutch_01a: clutch bag */
#define G6_PROP_BAG_LAPTOP_01A               0x5b9390bf5896ddb7ULL /* prop_am_bag_laptop_01a: laptop bag */
#define G6_PROP_BACKPACK_01A                 0x73cf13e2cfb27510ULL /* prop_am_backpack_01a: backpack */
#define G6_PROP_BALACLAVA_01A                0xc067209021d50ce9ULL /* prop_am_balaclava_01a: heist balaclava mask */
#define G6_PROP_PED_HANDCUFFS_01A            0x920224233e69e206ULL /* prop_am_ped_handcuffs_01a: handcuffs */
#define G6_PROP_PED_PRYBAR_01A               0x3277b214739c9f68ULL /* prop_am_ped_prybar_01a: handheld prybar */
#define G6_PROP_PED_FLARE_01A                0xfd0781da0fad960bULL /* prop_am_ped_flare_01a: handheld road flare */
#define G6_PROP_PADLOCK_01A                  0xfe5d4cc85628fb0eULL /* prop_am_padlock_01a: padlock */
#define G6_PROP_JERRYCAN_01A                 0x551b82612392c67eULL /* prop_am_jerrycan_01a: fuel jerrycan */
#define G6_PROP_EXTINGUISHER_01A             0xafda93a0a9930cbbULL /* prop_am_extinguisher_01a: fire extinguisher */
#define G6_PROP_SYRINGE_01A                  0x509e858fb43cb953ULL /* prop_am_syringe_01a: syringe */
#define G6_PROP_PILLS_BOTTLE_02A             0xb1dbbdcb99195042ULL /* prop_am_com_pills_bottle_02a: pill bottle */
#define G6_PROP_DEFIBRILLATOR_01A            0x59d0246447abe4c3ULL /* prop_am_defibrillator_01a: defibrillator */
#define G6_PROP_METALDETECTOR_01A            0xc4dc79aa0aaa98beULL /* prop_am_metaldetector_01a: metal detector */

/* World, Street, Barriers, Crates, Tools & Vice Beach (33) */
#define G6_PROP_ROADCONE_01A                 0x3505fbfe0f42198fULL /* prop_am_roadcone_01a: traffic road cone */
#define G6_PROP_BARRIER_CONCRETE_01A         0x998b1d3cec399c07ULL /* prop_am_barrier_concrete_01a: concrete jersey barrier */
#define G6_PROP_BARRIER_PLASTIC_01A          0xa5d1099a028d7f95ULL /* prop_am_barrier_plastic_01a: plastic road barrier */
#define G6_PROP_BARRIER_METAL_01A            0x8bce207d58920ab0ULL /* prop_am_barrier_metal_01a: metal crowd barrier */
#define G6_PROP_BARRIER_ROPE_01A             0xe5fe713520b499b4ULL /* prop_am_barrier_rope_01a: VIP stanchion rope barrier */
#define G6_PROP_BOLLARD_01A                  0x14436a59f2733459ULL /* prop_am_bollard_01a: street bollard */
#define G6_PROP_SANDBAG_01A                  0x5bb993a1578ad7b2ULL /* prop_am_sandbag_01a: sandbag barricade */
#define G6_PROP_CRATE_WOOD_01B               0x9a2f678780054c14ULL /* prop_am_crate_wood_01b: wooden crate */
#define G6_PROP_CRATE_METAL_01A              0x2a71f7a123023d41ULL /* prop_am_crate_metal_01a: metal crate */
#define G6_PROP_CRATE_PLASTIC_01A            0x9fcd2050cdd6359eULL /* prop_am_crate_plastic_01a: plastic crate */
#define G6_PROP_BARREL_METAL_01A             0x594066c8ae7fec66ULL /* prop_am_barrel_metal_01a: metal barrel */
#define G6_PROP_BARREL_PLASTIC_01A           0xf3c2d20892eea9c5ULL /* prop_am_barrel_plastic_01a: plastic barrel */
#define G6_PROP_PALLET_01A                   0xcbc9802859bf888aULL /* prop_am_pallet_01a: wooden pallet */
#define G6_PROP_CONTAINER_01A                0x37dc370ee2ede8fcULL /* prop_am_container_01a: shipping container */
#define G6_PROP_DUMPSTER_01A                 0x562d22a2b2a59d6aULL /* prop_am_dumpster_01a: dumpster */
#define G6_PROP_SIGN_STOP_01A                0x56315d4581855f43ULL /* prop_am_sign_stop_01a: stop sign */
#define G6_PROP_FIREHYDRANT_01A              0x8a71eb2c1c204212ULL /* prop_am_firehydrant_01a: fire hydrant */
#define G6_PROP_GENERATOR_01A                0xbd3c418c20aa936dULL /* prop_am_generator_01a: portable generator */
#define G6_PROP_TOOL_CROWBAR_01A             0x4164f633c3194b9fULL /* prop_am_tool_crowbar_01a: crowbar */
#define G6_PROP_TOOL_DRILL_01A               0x99d2ae3f5c3fac90ULL /* prop_am_tool_drill_01a: power drill */
#define G6_PROP_TOOL_HAMMER_01A              0x4d25931b33c51771ULL /* prop_am_tool_hammer_01a: hammer */
#define G6_PROP_TOOL_SLEDGEHAMMER_01A        0x9c4d0af149809a5dULL /* prop_am_tool_sledgehammer_01a: sledgehammer */
#define G6_PROP_TOOL_WRENCH_01A              0xf751f019551d56a1ULL /* prop_am_tool_wrench_01a: wrench */
#define G6_PROP_TOOLBOX_01A                  0x8dfaab9cee48f691ULL /* prop_am_toolbox_01a: toolbox */
#define G6_PROP_CHAINSAW_01A                 0xcbdefcae0147919bULL /* prop_am_chainsaw_01a: chainsaw */
#define G6_PROP_SURFBOARD_01A                0xc1114394a87fb245ULL /* prop_am_surfboard_01a: Vice Beach surfboard */
#define G6_PROP_BEACHBALL_01A                0xe5f2391d468c4722ULL /* prop_am_beachball_01a: beach ball */
#define G6_PROP_PARASOL_01A                  0x34d5cbbd0affb61fULL /* prop_am_parasol_01a: beach parasol */
#define G6_PROP_LOUNGER_01C                  0x230361528a079d6eULL /* prop_am_lounger_01c: pool/beach lounger */
#define G6_PROP_BARBELL_01A                  0x55ef95680a502ab8ULL /* prop_am_barbell_01a: gym barbell */
#define G6_PROP_DUMBBELL_01A                 0x4301afb02f8d1734ULL /* prop_am_dumbbell_01a: gym dumbbell */
#define G6_PROP_POOL_TABLE_01A               0x85d0327384c390fcULL /* prop_am_pool_table_01a: billiards pool table */
#define G6_PROP_DARTBOARD_01A                0x0334b0f32d78d6c5ULL /* prop_am_dartboard_01a: dartboard */

/* Vehicles: Super / Sports (36) */
#define G6_VEH_BANSHEE                       0x4892be1f9e76de37ULL
#define G6_VEH_CARBONIZZARE                  0xab50f48174204e80ULL
#define G6_VEH_CHEETAH2                      0xa7f6af9f0637077cULL
#define G6_VEH_COMET7                        0xf061c09618df81f2ULL
#define G6_VEH_COMETRETRO                    0xd13c87879edbae35ULL
#define G6_VEH_COQUETTE                      0xeaaf21f38026627dULL
#define G6_VEH_COQUETTE2                     0xd71b36a1bd18a62cULL
#define G6_VEH_COQUETTE4                     0x96f79e5e3405b7e9ULL
#define G6_VEH_CYPHER                        0x321b763d05866badULL
#define G6_VEH_DRAFTER                       0x23c17ee8ed35894aULL
#define G6_VEH_ELEGY                         0xd3a19cece719c563ULL
#define G6_VEH_EMERUS                        0x9132b1fa6b156c7cULL
#define G6_VEH_FR36                          0xd8ad81c94214c243ULL
#define G6_VEH_FURIA                         0x53a3f4ae497e0c3bULL
#define G6_VEH_FUTO                          0x4c4015feb328af2cULL
#define G6_VEH_GROWLER                       0x45f41128d3e3cce2ULL
#define G6_VEH_INFERNUS2                     0x541613f9417c82baULL
#define G6_VEH_ITALIRSX                      0xfc18ef4cce88602dULL
#define G6_VEH_JUGULAR                       0x910b1f8191b0be04ULL
#define G6_VEH_MAMBAGT                       0x7bc49229355a3150ULL
#define G6_VEH_NEON                          0xe37cf089bdafe9f0ULL
#define G6_VEH_PARAGON                       0xd97cb42a0c5cc67dULL
#define G6_VEH_PENUMBRA                      0xf213540d1a44a7f7ULL
#define G6_VEH_RAIDEN                        0xf2126b1fe8e6e83cULL
#define G6_VEH_SCHAFTER3                     0x503d4b6178ed53ffULL
#define G6_VEH_SCHAFTERS                     0xfc18bb001eeeab2fULL
#define G6_VEH_SENTINELCLASSIC2              0x4956e53afb9ae09aULL
#define G6_VEH_SUGOI                         0x370be17e0b6b7ed5ULL
#define G6_VEH_SULTAN                        0x17e47fd641c94862ULL
#define G6_VEH_TAILGATER2                    0x973e6181f0d879ddULL
#define G6_VEH_TEMPESTA                      0xc5dfeb180225a12aULL
#define G6_VEH_THRAX                         0x98616824b640027aULL
#define G6_VEH_VECTRE                        0xcad62db35e82d608ULL
#define G6_VEH_VSTR                          0xfd47a5ec186f2e11ULL
#define G6_VEH_ZION2                         0x460ae9e4bc7992d1ULL
#define G6_VEH_ZORRUSSO                      0xe2db600c92ac9f01ULL

/* Vehicles: Muscle / Classics / Sedans / Coupes (42) */
#define G6_VEH_ASTEROPE2                     0x3e06c57806fdecd2ULL
#define G6_VEH_BLISTA2                       0x2c2aed8cdc208c27ULL
#define G6_VEH_BUCCANEER                     0x5e9e7a5f19dc7a1aULL
#define G6_VEH_BUFFALO                       0x4a107770fe63d53aULL
#define G6_VEH_BUFFALO6                      0x006fb8715d528caeULL
#define G6_VEH_CHAVOSXS                      0x08b52b6b0c6d8f2cULL
#define G6_VEH_CHINO                         0x6b51dde796318472ULL
#define G6_VEH_DEVIANT                       0xa6476a758597b199ULL
#define G6_VEH_DOMINATOR                     0x01a1ae9ab2380f78ULL
#define G6_VEH_DOMINATOR7                    0xc9b18cf6b7ccf553ULL
#define G6_VEH_DOMINATOR9                    0x72d7bf7ed381ca0cULL
#define G6_VEH_DOMINATORCLASSIC              0x5c47104599aa0b25ULL
#define G6_VEH_EMPEROR                       0x8db3b5e206eaca67ULL
#define G6_VEH_FEROCI                        0x096412be222f408bULL
#define G6_VEH_FORTUNE                       0x14b868d41cbf2b96ULL
#define G6_VEH_GAUNTLET4                     0x1e4c5b339626c217ULL
#define G6_VEH_GAUNTLET5                     0x89a0fb6c8537830eULL
#define G6_VEH_HEMMING                       0x743d62fabe07d567ULL
#define G6_VEH_HERMES                        0xd15b07ba93b816bdULL
#define G6_VEH_HUSTLER                       0x2f81c06cc0a606b0ULL
#define G6_VEH_IMPALER5                      0xa8f68ce7e46e0d83ULL
#define G6_VEH_IMPALER6                      0x263bed25be0a4afaULL
#define G6_VEH_INTRUDER                      0xf859babfba9680c7ULL
#define G6_VEH_MANANA                        0x3ff96578a9e94cceULL
#define G6_VEH_MERITLX                       0xd955dff62d34d472ULL
#define G6_VEH_PHOENIX                       0x7d409a35dad5745bULL
#define G6_VEH_PICADOR                       0x0bf60e4074345147ULL
#define G6_VEH_PMP700                        0x3907b800d6180fb1ULL
#define G6_VEH_PRIMO                         0x334a71c4c0f2e29eULL
#define G6_VEH_RUINER                        0xfd7543f31248ca3aULL
#define G6_VEH_SLAMVAN                       0xc5101d817a676095ULL
#define G6_VEH_STALLION                      0x48ae8b3ad2bcf538ULL
#define G6_VEH_STANIER                       0x72373068d9e0599eULL
#define G6_VEH_TAO                           0xfa7e8f53297907dcULL
#define G6_VEH_TULIP                         0x3d45e1e69ec09232ULL
#define G6_VEH_TULIP2                        0x606b327520962239ULL
#define G6_VEH_VAMOS                         0x4d2a4f546914f0a4ULL
#define G6_VEH_VIGERO3                       0x30034415462a23e1ULL
#define G6_VEH_VIVANITE                      0xbcaf15c845737bddULL
#define G6_VEH_VOYAGER                       0x2d3ad15fd56bcbc0ULL
#define G6_VEH_WILLARD                       0xb30f87fe30ca5ac0ULL
#define G6_VEH_WINDSOR2                      0xe35f4c932b2e9c3fULL

/* Vehicles: SUVs / Trucks / Off-Road / Vans (54) */
#define G6_VEH_ALEUTIAN                      0x96ced66c211414edULL
#define G6_VEH_ASTRON                        0x233129ad7f008ccfULL
#define G6_VEH_BALLER2                       0xac66da55bed1eb5fULL
#define G6_VEH_BALLER8                       0x40992ee4e6b8203dULL
#define G6_VEH_BANDITO                       0xae4c6db4025ab2feULL
#define G6_VEH_BFINJECTION4                  0xe1548070616d0eaaULL
#define G6_VEH_BISON                         0x81bdc927ee9c8d03ULL
#define G6_VEH_BISON4                        0x6034e585c058fd02ULL
#define G6_VEH_BISON900                      0x9f29df31fb88898fULL
#define G6_VEH_BISON1800                     0x090032e09079f6feULL
#define G6_VEH_BISON3800                     0x8f3af4a6d6096ae5ULL
#define G6_VEH_BLADE500                      0x0af5430c4343839eULL
#define G6_VEH_BOBCATXL                      0x5003005b5d442414ULL
#define G6_VEH_BURRITO                       0x6d2e53bdc0867be1ULL
#define G6_VEH_CARACARA4X4                   0x72ff33cb56cbafcbULL
#define G6_VEH_CAVALCADE3                    0xe10ec77986103679ULL
#define G6_VEH_CONTENDER                     0xdeac79748cd8cb2cULL
#define G6_VEH_DORADO                        0x109c27150483cb0fULL
#define G6_VEH_DUBSTA                        0x2e0b7176d1978a5cULL
#define G6_VEH_GANADO                        0x65a46d35b8a9cfadULL
#define G6_VEH_GRANGER                       0x1226efafee3cce80ULL
#define G6_VEH_GRESLEYXT                     0x879e06ecbd2569e2ULL
#define G6_VEH_HELLION                       0xfdf0d712cd97f52cULL
#define G6_VEH_JOURNEY                       0x21d5061307a28edcULL
#define G6_VEH_JUBILEE                       0xdfedafe6af0544caULL
#define G6_VEH_KAMACHO                       0x42dc813eb4c33611ULL
#define G6_VEH_LANDSTALKER2                  0x0969e976d376e60bULL
#define G6_VEH_MARSHALL                      0x218ed6596df2b209ULL
#define G6_VEH_MESA                          0xbfb1b6cf400d352aULL
#define G6_VEH_MINIVAN                       0xafb9906d03f76a66ULL
#define G6_VEH_MONTAGNE                      0xab8a9425d879b1c4ULL
#define G6_VEH_MONTAGNEPU                    0xf8725d4d916c3935ULL
#define G6_VEH_MONTAGNEXL                    0xa50f1e0137dd851fULL
#define G6_VEH_OUTLAW                        0x047f7e807b407545ULL
#define G6_VEH_PATRIOT3                      0x4f973e5e23201eb3ULL
#define G6_VEH_RANCHER                       0xfdc2384703533c75ULL
#define G6_VEH_REBEL                         0xe6d023b848f1a02cULL
#define G6_VEH_REBLAGTS                      0x98df87f7f6f8963dULL
#define G6_VEH_RECLAIMER                     0x2c53994d504cb073ULL
#define G6_VEH_RECLAIMERCLASSIC              0x272cfea2b47c0a26ULL
#define G6_VEH_RIATA                         0x1798b68c10f9c5d6ULL
#define G6_VEH_RIATACLASSIC                  0xfd9fb6022cd2e727ULL
#define G6_VEH_RUMPO                         0xf1f7ff01f23fe089ULL
#define G6_VEH_SANDKING_4DR                  0x5414b212485df7c9ULL
#define G6_VEH_SANDKINGXT                    0x0bc314db3e5ff14fULL
#define G6_VEH_SPEEDO                        0xfbe64412fd712ce6ULL
#define G6_VEH_SWAMP                         0x1064ea864c37f874ULL
#define G6_VEH_TOROS                         0xa01897a6cc17886aULL
#define G6_VEH_WALTON                        0xb74b3dc9ef39491eULL
#define G6_VEH_XLS                           0x4baa0f622bbab2adULL
#define G6_VEH_YOSEMITE                      0x3a3b70bc9faedee9ULL
#define G6_VEH_YOSEMITE1500                  0x896c98e9e590c2ebULL
#define G6_VEH_YOUGA2                        0x9694ffec76339500ULL
#define G6_VEH_YOUGAXL                       0x96e180fbd7265f71ULL

/* Vehicles: Bikes / Cycles / Quads (20) */
#define G6_VEH_AVARUS                        0x94a0ad092c470c9dULL
#define G6_VEH_BLAZER4                       0xf72d33977c9e3bbbULL
#define G6_VEH_BMX                           0x70d54e4d43616bcbULL
#define G6_VEH_CARBONRS                      0x736d06980a834213ULL
#define G6_VEH_CLIFFHANGER                   0x0664e3ecef2012c2ULL
#define G6_VEH_CRUISER                       0xc90b5928e300da7fULL
#define G6_VEH_DOUBLE                        0xbbe573f0b7da49a8ULL
#define G6_VEH_ENDURO                        0xc63881012176a9d4ULL
#define G6_VEH_ESSKEY                        0x87b6c9b709dd0b2fULL
#define G6_VEH_FCR                           0xc7f646cd87f9a2f4ULL
#define G6_VEH_LECTRO                        0x3e6c5cf47eb6609dULL
#define G6_VEH_MANCHEZ                       0x502184dcceadec47ULL
#define G6_VEH_MB210                         0x449a8943a9da8b26ULL
#define G6_VEH_MOBILITYSCOOTER               0x3cbd42c50f146e14ULL
#define G6_VEH_NIGHTBLADE2                   0xa31effe428b7274cULL
#define G6_VEH_SANCHEZ                       0x10d323d555ac74dbULL
#define G6_VEH_SCORCHER                      0xb8a9409bd69c586cULL
#define G6_VEH_TRIBIKE                       0xc6886898e7aae4afULL
#define G6_VEH_VERUS                         0x4b82320cc5293143ULL
#define G6_VEH_ZOMBIEB                       0xabc6a0af403d7b74ULL

/* Vehicles: Emergency / Military (9) */
#define G6_VEH_AMBULANCE                     0x3b0670bea7102573ULL
#define G6_VEH_AMBULANCE2                    0x4987c27afc041e6dULL
#define G6_VEH_APC                           0x3e44c05a19e2ebbdULL
#define G6_VEH_COASTGUARD                    0x12ad0beccb5de87cULL
#define G6_VEH_FIRETRUK2                     0x9f174535f0776a5bULL
#define G6_VEH_POLMAV                        0x58fc7079f9a30abaULL
#define G6_VEH_RHINO                         0x833f7939ecb6a4e3ULL
#define G6_VEH_RIOT                          0x0bb9fdefc4bde3dbULL
#define G6_VEH_STOCKADE                      0xbd6121ad56729dc4ULL

/* Vehicles: Aircraft (Planes & Helicopters) (19) */
#define G6_VEH_BUZZARD                       0x964e35f77d2e6f77ULL
#define G6_VEH_CARGOBOB                      0x27169b29eb40b641ULL
#define G6_VEH_DODO                          0xafbe251620daf34dULL
#define G6_VEH_DUSTER                        0xa44599a225b944eeULL
#define G6_VEH_DUSTER2                       0x01707a893e970344ULL
#define G6_VEH_GROUSE                        0xd9b8ece077b55d68ULL
#define G6_VEH_JET                           0x719e595bd68e4625ULL
#define G6_VEH_JET2                          0xc4b9356855245200ULL
#define G6_VEH_LAZER                         0x6c0088be0b1440a1ULL
#define G6_VEH_MALLARD                       0xf9c61f0e90752bedULL
#define G6_VEH_MAMMATUS                      0x67a1cbfe0addfd54ULL
#define G6_VEH_MAVERICK                      0x7261f9eaa39b720eULL
#define G6_VEH_NIMBUS                        0xe083106878133705ULL
#define G6_VEH_SEASPARROW                    0xa71a14de62abc578ULL
#define G6_VEH_SHAMAL                        0xa12d0adfb58e0bc1ULL
#define G6_VEH_SUPERVOLITO                   0x1b71d2901009eb57ULL
#define G6_VEH_SWIFT                         0x82db2b6c2c21a79aULL
#define G6_VEH_VALKYRIE                      0x8be72b3190f3264eULL
#define G6_VEH_VOLATUS                       0xd1ac77f0e14dbc67ULL

/* Vehicles: Boats / Watercraft (7) */
#define G6_VEH_DINGHY                        0xca0d7cd291657c2aULL
#define G6_VEH_KAYAK                         0x590417b30b283c70ULL
#define G6_VEH_MARQUIS                       0xbacefd457e065833ULL
#define G6_VEH_PONTOON                       0x786497c08fd081f8ULL
#define G6_VEH_SEACAB                        0x00408eadca42bef4ULL
#define G6_VEH_SEASHARK                      0x22e9ae3cd4dc5effULL
#define G6_VEH_SQUALO                        0x1894b0c683e7e218ULL

/* Vehicles: Commercial / Service / Industrial / Trains / Trailers (40) */
#define G6_VEH_AIRBUS                        0xeebae6ad3830e800ULL
#define G6_VEH_AIRTUG                        0xf5ccdb992ca0bfd0ULL
#define G6_VEH_BALETRAILER                   0x36a5593334cf0b3aULL
#define G6_VEH_BENSON                        0xb1aabbe379e6c06bULL
#define G6_VEH_BIFF                          0xddef8843112b2f92ULL
#define G6_VEH_BOXVILLE                      0xefbde46d13a6e565ULL
#define G6_VEH_BULLDOZER                     0xdb4399e43a1c19deULL
#define G6_VEH_BUS2                          0x684a6b97b6b0ac27ULL
#define G6_VEH_CADDY                         0x7859cdc26928ce2dULL
#define G6_VEH_CADDY2                        0xb961de72c18edf77ULL
#define G6_VEH_COACH                         0x49bcb0cd2d5cee43ULL
#define G6_VEH_CRANE                         0xf93024c990fa5beeULL
#define G6_VEH_DIGGER                        0xc5d7b9cd1ca9d5deULL
#define G6_VEH_DUMP                          0x14a504b2366c4081ULL
#define G6_VEH_FORKLIFT                      0x1e24e10baa8f013aULL
#define G6_VEH_FREIGHT                       0x9c1ef98e53d915cfULL
#define G6_VEH_FREIGHTCAR                    0x9d6ce81487aafe39ULL
#define G6_VEH_FREIGHTGRAIN                  0x64784d26585b4c19ULL
#define G6_VEH_FREIGHTTRAILER                0x1d8b67fc5923e749ULL
#define G6_VEH_GRAINTRAILER                  0xe629c6719a92536fULL
#define G6_VEH_HAULER                        0xa2d98d0bff75babbULL
#define G6_VEH_METROTRAIN2                   0x0d9ca116d9c1b64aULL
#define G6_VEH_MULE                          0x2e5f37f8732e594fULL
#define G6_VEH_PACKER                        0xd9dfb2a33dcc6cd0ULL
#define G6_VEH_PHANTOM3                      0xefa16c1fc306c197ULL
#define G6_VEH_RENTALBUS                     0x8fdcf2bd589c7ca0ULL
#define G6_VEH_RIPLEY                        0x61e7a0a5901b7f5cULL
#define G6_VEH_RUBBLE                        0xa8e5b3b75595f855ULL
#define G6_VEH_SPRAYER                       0x87b4c6dc5b0f23aeULL
#define G6_VEH_TACO                          0x17cbd2686317a450ULL
#define G6_VEH_TANKERCAR                     0xdded95fd84dec483ULL
#define G6_VEH_TIPTRUCK                      0x81641535832fbd74ULL
#define G6_VEH_TOWTRUCK                      0x3f0d910b190db6fcULL
#define G6_VEH_TRACTOR2                      0x384976e3228fb145ULL
#define G6_VEH_TRAILERBOX                    0x8ab3b730a31fa764ULL
#define G6_VEH_TRAILERCAR                    0x1ae7fb9402b19c09ULL
#define G6_VEH_TRAILERS                      0xfe29572e616c25adULL
#define G6_VEH_TRAILERSMALL                  0x7d26acdbd3bcb481ULL
#define G6_VEH_TRAIN                         0xb93e52d4dd9036ffULL
#define G6_VEH_WASTELANDER                   0x37bbc46694970469ULL

/* Weapons & Attachments (24) */
#define G6_WPN_KNIFE_01                      0xa5cc794af8aaf42eULL /* w_me_knife_01 */
#define G6_WPN_KNIFE_02                      0x8d28a90e1da5d260ULL /* w_me_knife_02 */
#define G6_WPN_KNIFE_03                      0xfd1dbb21809ee14fULL /* w_me_knife_03 */
#define G6_WPN_KNIFE_04                      0x060208a4fbf5c7f8ULL /* w_me_knife_04 */
#define G6_WPN_KNIFE_05                      0xcd3371eb605b8286ULL /* w_me_knife_05 */
#define G6_WPN_KNIFE_06                      0x3d2fd0256465e0d4ULL /* w_me_knife_06 */
#define G6_WPN_KNIFE_07                      0x6fb7d6ce031176cdULL /* w_me_knife_07 */
#define G6_WPN_BASEBALLBAT_01                0x1b2f3b04d7780028ULL /* w_me_baseballbat_01 */
#define G6_WPN_BASEBALLBAT_02                0x67cd3906395404ebULL /* w_me_baseballbat_02 */
#define G6_WPN_BATON_01                      0x90b4e12224b50826ULL /* w_me_baton_01 */
#define G6_WPN_KNUCKLE_01                    0x0cd2695ed9735e02ULL /* w_me_knuckle_01 */
#define G6_WPN_MACHETE_01                    0xd4154fdc1593580eULL /* w_me_machete_01 */
#define G6_WPN_POOLCUE_01                    0x05f8cb15e1b72292ULL /* w_me_poolcue_01 */
#define G6_WPN_FLAREGUN_01                   0xa28c51b248ebef6eULL /* w_lr_flaregun_01 */
#define G6_WPN_SPEARGUN                      0x66a4ce75755e9ea6ULL /* w_lr_speargun */
#define G6_WPN_GRENADE_01                    0x9e379010eea1e48cULL /* w_ex_grenade_01 */
#define G6_WPN_MOLOTOV_01                    0x6cf00997711a6e1dULL /* w_ex_molotov_01 */
#define G6_WPN_FLASHBANG_01                  0xfe740115588deb06ULL /* w_ex_flashbang_01 */
#define G6_WPN_AR_ADB_01                     0x27d5c6bdefb1af03ULL /* w_ar_adb_01 (new) */
#define G6_WPN_MG_ADB_01                     0x1902d153ebbec3c0ULL /* w_mg_adb_01 (new) */
#define G6_WPN_SUPPRESSOR_01                 0xc24135e1915de3e9ULL /* w_at_suppressor_01 */
#define G6_WPN_SUPPRESSOR_02                 0x704e832b13d9f9b8ULL /* w_at_suppressor_02 */
#define G6_WPN_ANGLEDGRIP_01                 0xa74ecf99a94947beULL /* w_at_angledgrip_01 (new) */
#define G6_WPN_ANGLEDGRIP_02                 0x170ffa4053f2c32cULL /* w_at_angledgrip_02 (new) */

/* Story & Cutscene Peds (76) */
#define G6_PED_CS_ABEL                       0xf9b2513afa3db54cULL
#define G6_PED_CS_ALEX                       0x82c9b1297f82b78fULL
#define G6_PED_CS_ALI                        0xe51c07d47574e857ULL
#define G6_PED_CS_ALICIA                     0x04531ad4b3db3b07ULL
#define G6_PED_CS_ANDREA                     0xe9648a99e2870f62ULL
#define G6_PED_CS_ANDY                       0xf2e14bd4fcebb54fULL
#define G6_PED_CS_BAILEY                     0x34e708a23009ddb6ULL
#define G6_PED_CS_BERT                       0x2b7c732faac1d224ULL
#define G6_PED_CS_BILLY                      0xd6883f2119d3cf93ULL
#define G6_PED_CS_BJ                         0xe6cba91c740faa34ULL
#define G6_PED_CS_BRIANA                     0x6a5a1e6a82d9b48cULL
#define G6_PED_CS_BUD                        0xa742d56542b22aeaULL
#define G6_PED_CS_CAL                        0x78b26fde46360cd8ULL
#define G6_PED_CS_CAMERON                    0x9848b1fdd0fe7391ULL
#define G6_PED_CS_CASS                       0x326c6b5ffbc242a2ULL
#define G6_PED_CS_CASTRO                     0xae4accbf83946854ULL
#define G6_PED_CS_CHESTER                    0x0273b6861bee4f7bULL
#define G6_PED_CS_CHUCK                      0xbe3dfbe5e49a3b8dULL
#define G6_PED_CS_COURTNEY                   0x300908822906a50cULL
#define G6_PED_CS_DANNY                      0x7fc4f554eaf56172ULL
#define G6_PED_CS_DAVE                       0xda51d9d76a9c8cb1ULL
#define G6_PED_CS_DONNIE                     0x83f67ab793458094ULL
#define G6_PED_CS_DOUG                       0xe9de170957de53d4ULL
#define G6_PED_CS_DREQUAN                    0x7bece0542858499bULL
#define G6_PED_CS_ERNESTO                    0xa7832c67cbfb22deULL
#define G6_PED_CS_FELIPE                     0xb530f1d8bea1bb96ULL
#define G6_PED_CS_FRANK                      0xe4c1bf3f1bc25ab6ULL
#define G6_PED_CS_FREDDIE                    0x3c19dc56336ca738ULL
#define G6_PED_CS_GABRIEL                    0x078cc8019e6f59ccULL
#define G6_PED_CS_HANK                       0x9011e026190e714dULL
#define G6_PED_CS_IRIS                       0x2b08683b167608fbULL
#define G6_PED_CS_ISABELLA                   0x5759723834db9660ULL
#define G6_PED_CS_JANET                      0x13d35083c674335aULL
#define G6_PED_CS_JANICE                     0x925d0fe954abf111ULL
#define G6_PED_CS_JEFF                       0x8d8ead865b4f77adULL
#define G6_PED_CS_JEREMY                     0x3540f0744e04d1e1ULL
#define G6_PED_CS_JESS                       0x522007f2e2d2e61dULL
#define G6_PED_CS_JOEY                       0xceb6a4f38c4b2053ULL
#define G6_PED_CS_JORDAN                     0x3476b4c63ccbbcfdULL
#define G6_PED_CS_KAI                        0xd52b14ab471f5eb6ULL
#define G6_PED_CS_KARIM                      0xf04e30c86aed4edbULL
#define G6_PED_CS_KAT                        0xc109b0fcfa934ae2ULL
#define G6_PED_CS_KYLE                       0xf096e6b4aad30ec3ULL
#define G6_PED_CS_LEVI                       0xa7424d94da17ba53ULL
#define G6_PED_CS_LINDA                      0xda3d607f0cd55424ULL
#define G6_PED_CS_LUIS                       0x014aef1483635512ULL
#define G6_PED_CS_MANDY                      0x95460bfdb3907738ULL
#define G6_PED_CS_MANUEL                     0x6fbcd3781c5fd4d0ULL
#define G6_PED_CS_MARCEL                     0x9e284887cdd94a13ULL
#define G6_PED_CS_MARCO                      0x0a231e3cf60fec44ULL
#define G6_PED_CS_MISSY                      0xed6158d43a843656ULL
#define G6_PED_CS_NICOLE                     0x2d01873c887f0976ULL
#define G6_PED_CS_NOAH                       0xdc81117a423193d2ULL
#define G6_PED_CS_NULL                       0x2e7fc7fece246c89ULL
#define G6_PED_CS_PERCY                      0x643cbe8adddc9c02ULL
#define G6_PED_CS_RAUL                       0x0520920fdf951443ULL
#define G6_PED_CS_RAYMOND                    0x802a4242f58999e5ULL
#define G6_PED_CS_RHONDA                     0x8e62d2355b0825ddULL
#define G6_PED_CS_RITA                       0x86a6f8559532c11bULL
#define G6_PED_CS_ROSCOE                     0xfc8b0d7f53e843cdULL
#define G6_PED_CS_ROYCE                      0x0067870d24445e05ULL
#define G6_PED_CS_SANDY                      0x3746f6d0a9f151e2ULL
#define G6_PED_CS_SELINA                     0x138d0fad85de3de1ULL
#define G6_PED_CS_SHANE                      0xf80f6f17b225274aULL
#define G6_PED_CS_SPARKY                     0xccc9f72eb8f17fbeULL
#define G6_PED_CS_STEFANIE                   0x8b25fb11bca90835ULL
#define G6_PED_CS_THEO                       0x693d0f612e97a026ULL
#define G6_PED_CS_TYLER                      0xe10558767ec539c2ULL
#define G6_PED_CS_VALENTINA                  0x93c2cf3838498dd7ULL
#define G6_PED_CS_VANESSA                    0xa1cb1f3b634536daULL
#define G6_PED_CS_VICKI                      0x63073d1ee4a0783aULL
#define G6_PED_CS_WAX                        0x91c022b6a00aaf95ULL
#define G6_PED_CS_WYMAN                      0x76596606902da9b0ULL
#define G6_PED_CS_YOLANDA                    0x10998ccad8ecaa4cULL
#define G6_PED_CS_YVONNE                     0xc4ea666d0ed24750ULL
#define G6_PED_CS_ZACH                       0x045ac109d9567a91ULL
