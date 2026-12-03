# GTA VI Asset, Skeleton & Memory Reference

> **Build:** `PPSA38500 v01.002.001`  
> **Model Hash Algorithm:** `MurmurHash3-x64-128 low-64 (lowercase, seed 0)`  
> **Archetype Hashes Found in Memory:** `35,957` (`database/live_hashes.txt`)  
> **Clip Dictionaries Found in Memory:** `1,917` dicts / `3,039` clips (`database/live_clip_dicts.txt`); `0` clip names are corrupt and `1,741` dicts list no clips

Use `python3 tools/gta6_search.py {clips,props,natives,bones,memory} <keyword>` to search the databases.

## Curated Models (349 entries)

Every hash is in the live archetype dump. That shows the archetype was resident, not that it spawns or drives.

### Cash & Bill Props (3)

| Model Name | MurmurHash3-64 | Notes |
|---|---|---|
| `prop_am_com_cash_pile_pocket_01a` | `0xefffd54f1d2716a5` | 8.5x17.7x0.4cm thin fanned bills (spawned on PS5 by standalone money-spread) |
| `prop_am_com_cash_roll_pocket_01a` | `0xc8ebed70abe6c7a3` | rubber-banded pocket cash roll |
| `prop_am_com_cash_bundle_01e` | `0x30310b5ae0cb1aa4` | 8.6x18.6x11.8cm fat cash brick |

### Luxury & Handheld Props (19)

| Model Name | MurmurHash3-64 | Notes |
|---|---|---|
| `prop_am_playing_cards_02a` | `0x91faa89478ed7733` | flat playing cards |
| `prop_am_playing_cards_02b` | `0x5c6952a04d11ea11` | playing cards alt b |
| `prop_am_playing_cards_02c` | `0x4c9bc9e8a063c7de` | playing cards alt c |
| `prop_am_drink_champagne_01a` | `0xebe5cb2b869e8d5d` | champagne bottle |
| `prop_am_glass_champagne_01a` | `0x3b200e17d685e073` | champagne flute |
| `prop_am_drink_whiskey_01a` | `0x343d1d6d56e6de92` | whiskey bottle |
| `prop_am_drink_wine_01a` | `0x36d7b1708a89aeef` | wine bottle |
| `prop_am_ped_cigar_01a` | `0xc3fd797a0fa6a16c` | ped handheld cigar |
| `prop_am_blunt_01a` | `0x69439c8c64e86f64` | handheld blunt |
| `prop_am_joint_01a` | `0x954972cc61470de4` | handheld joint |
| `prop_am_vape_02a` | `0xe39523add46ab9cd` | handheld vape |
| `prop_am_lighter_01a` | `0x3e4ed5ea980f14e1` | lighter |
| `prop_am_microphone_01a` | `0x657af699263786ab` | microphone |
| `prop_am_smartphone_01a` | `0x27ff07a669b198f4` | smartphone |
| `prop_am_bag_briefcase_01a` | `0x273074fb26418a13` | briefcase |
| `prop_am_bag_clutch_01a` | `0xff6490e111c58072` | clutch bag |
| `prop_am_ped_ring_01a` | `0x0cadce398684923a` | ring |
| `prop_am_ped_dice_01a` | `0xc67087f83ae96bf0` | dice |
| `prop_am_passport_01a` | `0xf51db312c2d8ce8c` | passport |

### Melee & Thrown Weapon Models (24)

| Model Name | MurmurHash3-64 | Notes |
|---|---|---|
| `w_ar_adb_01` | `0x27d5c6bdefb1af03` | weapon/attachment archetype |
| `w_at_angledgrip_01` | `0xa74ecf99a94947be` | weapon/attachment archetype |
| `w_at_angledgrip_02` | `0x170ffa4053f2c32c` | weapon/attachment archetype |
| `w_at_suppressor_01` | `0xc24135e1915de3e9` | weapon/attachment archetype |
| `w_at_suppressor_02` | `0x704e832b13d9f9b8` | weapon/attachment archetype |
| `w_ex_flashbang_01` | `0xfe740115588deb06` | weapon/attachment archetype |
| `w_ex_grenade_01` | `0x9e379010eea1e48c` | weapon/attachment archetype |
| `w_ex_molotov_01` | `0x6cf00997711a6e1d` | weapon/attachment archetype |
| `w_lr_flaregun_01` | `0xa28c51b248ebef6e` | weapon/attachment archetype |
| `w_lr_speargun` | `0x66a4ce75755e9ea6` | weapon/attachment archetype |
| `w_me_baseballbat_01` | `0x1b2f3b04d7780028` | weapon/attachment archetype |
| `w_me_baseballbat_02` | `0x67cd3906395404eb` | weapon/attachment archetype |
| `w_me_baton_01` | `0x90b4e12224b50826` | weapon/attachment archetype |
| `w_me_knife_01` | `0xa5cc794af8aaf42e` | weapon/attachment archetype |
| `w_me_knife_02` | `0x8d28a90e1da5d260` | weapon/attachment archetype |
| `w_me_knife_03` | `0xfd1dbb21809ee14f` | weapon/attachment archetype |
| `w_me_knife_04` | `0x060208a4fbf5c7f8` | weapon/attachment archetype |
| `w_me_knife_05` | `0xcd3371eb605b8286` | weapon/attachment archetype |
| `w_me_knife_06` | `0x3d2fd0256465e0d4` | weapon/attachment archetype |
| `w_me_knife_07` | `0x6fb7d6ce031176cd` | weapon/attachment archetype |
| `w_me_knuckle_01` | `0x0cd2695ed9735e02` | weapon/attachment archetype |
| `w_me_machete_01` | `0xd4154fdc1593580e` | weapon/attachment archetype |
| `w_me_poolcue_01` | `0x05f8cb15e1b72292` | weapon/attachment archetype |
| `w_mg_adb_01` | `0x1902d153ebbec3c0` | weapon/attachment archetype |

### Story & Cutscene Ped Models (76)

| Model Name | MurmurHash3-64 | Notes |
|---|---|---|
| `cs_abel` | `0xf9b2513afa3db54c` | story/cutscene ped |
| `cs_alex` | `0x82c9b1297f82b78f` | story/cutscene ped |
| `cs_ali` | `0xe51c07d47574e857` | story/cutscene ped |
| `cs_alicia` | `0x04531ad4b3db3b07` | story/cutscene ped |
| `cs_andrea` | `0xe9648a99e2870f62` | story/cutscene ped |
| `cs_andy` | `0xf2e14bd4fcebb54f` | story/cutscene ped |
| `cs_bailey` | `0x34e708a23009ddb6` | story/cutscene ped |
| `cs_bert` | `0x2b7c732faac1d224` | story/cutscene ped |
| `cs_billy` | `0xd6883f2119d3cf93` | story/cutscene ped |
| `cs_bj` | `0xe6cba91c740faa34` | story/cutscene ped |
| `cs_briana` | `0x6a5a1e6a82d9b48c` | story/cutscene ped |
| `cs_bud` | `0xa742d56542b22aea` | story/cutscene ped |
| `cs_cal` | `0x78b26fde46360cd8` | story/cutscene ped |
| `cs_cameron` | `0x9848b1fdd0fe7391` | story/cutscene ped |
| `cs_cass` | `0x326c6b5ffbc242a2` | story/cutscene ped |
| `cs_castro` | `0xae4accbf83946854` | story/cutscene ped |
| `cs_chester` | `0x0273b6861bee4f7b` | story/cutscene ped |
| `cs_chuck` | `0xbe3dfbe5e49a3b8d` | story/cutscene ped |
| `cs_courtney` | `0x300908822906a50c` | story/cutscene ped |
| `cs_danny` | `0x7fc4f554eaf56172` | story/cutscene ped |
| `cs_dave` | `0xda51d9d76a9c8cb1` | story/cutscene ped |
| `cs_donnie` | `0x83f67ab793458094` | story/cutscene ped |
| `cs_doug` | `0xe9de170957de53d4` | story/cutscene ped |
| `cs_drequan` | `0x7bece0542858499b` | story/cutscene ped |
| `cs_ernesto` | `0xa7832c67cbfb22de` | story/cutscene ped |
| `cs_felipe` | `0xb530f1d8bea1bb96` | story/cutscene ped |
| `cs_frank` | `0xe4c1bf3f1bc25ab6` | story/cutscene ped |
| `cs_freddie` | `0x3c19dc56336ca738` | story/cutscene ped |
| `cs_gabriel` | `0x078cc8019e6f59cc` | story/cutscene ped |
| `cs_hank` | `0x9011e026190e714d` | story/cutscene ped |
| `cs_iris` | `0x2b08683b167608fb` | story/cutscene ped |
| `cs_isabella` | `0x5759723834db9660` | story/cutscene ped |
| `cs_janet` | `0x13d35083c674335a` | story/cutscene ped |
| `cs_janice` | `0x925d0fe954abf111` | story/cutscene ped |
| `cs_jeff` | `0x8d8ead865b4f77ad` | story/cutscene ped |
| `cs_jeremy` | `0x3540f0744e04d1e1` | story/cutscene ped |
| `cs_jess` | `0x522007f2e2d2e61d` | story/cutscene ped |
| `cs_joey` | `0xceb6a4f38c4b2053` | story/cutscene ped |
| `cs_jordan` | `0x3476b4c63ccbbcfd` | story/cutscene ped |
| `cs_kai` | `0xd52b14ab471f5eb6` | story/cutscene ped |
| `cs_karim` | `0xf04e30c86aed4edb` | story/cutscene ped |
| `cs_kat` | `0xc109b0fcfa934ae2` | story/cutscene ped |
| `cs_kyle` | `0xf096e6b4aad30ec3` | story/cutscene ped |
| `cs_levi` | `0xa7424d94da17ba53` | story/cutscene ped |
| `cs_linda` | `0xda3d607f0cd55424` | story/cutscene ped |
| `cs_luis` | `0x014aef1483635512` | story/cutscene ped |
| `cs_mandy` | `0x95460bfdb3907738` | story/cutscene ped |
| `cs_manuel` | `0x6fbcd3781c5fd4d0` | story/cutscene ped |
| `cs_marcel` | `0x9e284887cdd94a13` | story/cutscene ped |
| `cs_marco` | `0x0a231e3cf60fec44` | story/cutscene ped |
| `cs_missy` | `0xed6158d43a843656` | story/cutscene ped |
| `cs_nicole` | `0x2d01873c887f0976` | story/cutscene ped |
| `cs_noah` | `0xdc81117a423193d2` | story/cutscene ped |
| `cs_null` | `0x2e7fc7fece246c89` | story/cutscene ped |
| `cs_percy` | `0x643cbe8adddc9c02` | story/cutscene ped |
| `cs_raul` | `0x0520920fdf951443` | story/cutscene ped |
| `cs_raymond` | `0x802a4242f58999e5` | story/cutscene ped |
| `cs_rhonda` | `0x8e62d2355b0825dd` | story/cutscene ped |
| `cs_rita` | `0x86a6f8559532c11b` | story/cutscene ped |
| `cs_roscoe` | `0xfc8b0d7f53e843cd` | story/cutscene ped |
| `cs_royce` | `0x0067870d24445e05` | story/cutscene ped |
| `cs_sandy` | `0x3746f6d0a9f151e2` | story/cutscene ped |
| `cs_selina` | `0x138d0fad85de3de1` | story/cutscene ped |
| `cs_shane` | `0xf80f6f17b225274a` | story/cutscene ped |
| `cs_sparky` | `0xccc9f72eb8f17fbe` | story/cutscene ped |
| `cs_stefanie` | `0x8b25fb11bca90835` | story/cutscene ped |
| `cs_theo` | `0x693d0f612e97a026` | story/cutscene ped |
| `cs_tyler` | `0xe10558767ec539c2` | story/cutscene ped |
| `cs_valentina` | `0x93c2cf3838498dd7` | story/cutscene ped |
| `cs_vanessa` | `0xa1cb1f3b634536da` | story/cutscene ped |
| `cs_vicki` | `0x63073d1ee4a0783a` | story/cutscene ped |
| `cs_wax` | `0x91c022b6a00aaf95` | story/cutscene ped |
| `cs_wyman` | `0x76596606902da9b0` | story/cutscene ped |
| `cs_yolanda` | `0x10998ccad8ecaa4c` | story/cutscene ped |
| `cs_yvonne` | `0xc4ea666d0ed24750` | story/cutscene ped |
| `cs_zach` | `0x045ac109d9567a91` | story/cutscene ped |

### Top Vice City Vehicles (227)

| Model Name | MurmurHash3-64 | Notes |
|---|---|---|
| `banshee` | `0x4892be1f9e76de37` | class=super_sports (batchlod verified) |
| `carbonizzare` | `0xab50f48174204e80` | class=super_sports (batchlod verified) |
| `cheetah2` | `0xa7f6af9f0637077c` | class=super_sports (batchlod verified) |
| `comet7` | `0xf061c09618df81f2` | class=super_sports (batchlod verified) |
| `cometretro` | `0xd13c87879edbae35` | class=super_sports (batchlod verified) |
| `coquette` | `0xeaaf21f38026627d` | class=super_sports (batchlod verified) |
| `coquette2` | `0xd71b36a1bd18a62c` | class=super_sports (batchlod verified) |
| `coquette4` | `0x96f79e5e3405b7e9` | class=super_sports (batchlod verified) |
| `cypher` | `0x321b763d05866bad` | class=super_sports (batchlod verified) |
| `drafter` | `0x23c17ee8ed35894a` | class=super_sports (batchlod verified) |
| `elegy` | `0xd3a19cece719c563` | class=super_sports (batchlod verified) |
| `emerus` | `0x9132b1fa6b156c7c` | class=super_sports (batchlod verified) |
| `fr36` | `0xd8ad81c94214c243` | class=super_sports (batchlod verified) |
| `furia` | `0x53a3f4ae497e0c3b` | class=super_sports (batchlod verified) |
| `futo` | `0x4c4015feb328af2c` | class=super_sports (batchlod verified) |
| `growler` | `0x45f41128d3e3cce2` | class=super_sports (batchlod verified) |
| `infernus2` | `0x541613f9417c82ba` | class=super_sports (batchlod verified) |
| `italirsx` | `0xfc18ef4cce88602d` | class=super_sports (batchlod verified) |
| `jugular` | `0x910b1f8191b0be04` | class=super_sports (batchlod verified) |
| `mambagt` | `0x7bc49229355a3150` | class=super_sports (batchlod verified) |
| `neon` | `0xe37cf089bdafe9f0` | class=super_sports (batchlod verified) |
| `paragon` | `0xd97cb42a0c5cc67d` | class=super_sports (batchlod verified) |
| `penumbra` | `0xf213540d1a44a7f7` | class=super_sports (batchlod verified) |
| `raiden` | `0xf2126b1fe8e6e83c` | class=super_sports (batchlod verified) |
| `schafter3` | `0x503d4b6178ed53ff` | class=super_sports (batchlod verified) |
| `schafters` | `0xfc18bb001eeeab2f` | class=super_sports (batchlod verified) |
| `sentinelclassic2` | `0x4956e53afb9ae09a` | class=super_sports (batchlod verified) |
| `sugoi` | `0x370be17e0b6b7ed5` | class=super_sports (batchlod verified) |
| `sultan` | `0x17e47fd641c94862` | class=super_sports (batchlod verified) |
| `tailgater2` | `0x973e6181f0d879dd` | class=super_sports (batchlod verified) |
| `tempesta` | `0xc5dfeb180225a12a` | class=super_sports (batchlod verified) |
| `thrax` | `0x98616824b640027a` | class=super_sports (batchlod verified) |
| `vectre` | `0xcad62db35e82d608` | class=super_sports (batchlod verified) |
| `vstr` | `0xfd47a5ec186f2e11` | class=super_sports (batchlod verified) |
| `zion2` | `0x460ae9e4bc7992d1` | class=super_sports (batchlod verified) |
| `zorrusso` | `0xe2db600c92ac9f01` | class=super_sports (batchlod verified) |
| `asterope2` | `0x3e06c57806fdecd2` | class=muscle_classics_sedans (batchlod verified) |
| `blista2` | `0x2c2aed8cdc208c27` | class=muscle_classics_sedans (batchlod verified) |
| `buccaneer` | `0x5e9e7a5f19dc7a1a` | class=muscle_classics_sedans (batchlod verified) |
| `buffalo` | `0x4a107770fe63d53a` | class=muscle_classics_sedans (batchlod verified) |
| `buffalo6` | `0x006fb8715d528cae` | class=muscle_classics_sedans (batchlod verified) |
| `chavosxs` | `0x08b52b6b0c6d8f2c` | class=muscle_classics_sedans (batchlod verified) |
| `chino` | `0x6b51dde796318472` | class=muscle_classics_sedans (batchlod verified) |
| `deviant` | `0xa6476a758597b199` | class=muscle_classics_sedans (batchlod verified) |
| `dominator` | `0x01a1ae9ab2380f78` | class=muscle_classics_sedans (batchlod verified) |
| `dominator7` | `0xc9b18cf6b7ccf553` | class=muscle_classics_sedans (batchlod verified) |
| `dominator9` | `0x72d7bf7ed381ca0c` | class=muscle_classics_sedans (batchlod verified) |
| `dominatorclassic` | `0x5c47104599aa0b25` | class=muscle_classics_sedans (batchlod verified) |
| `emperor` | `0x8db3b5e206eaca67` | class=muscle_classics_sedans (batchlod verified) |
| `feroci` | `0x096412be222f408b` | class=muscle_classics_sedans (batchlod verified) |
| `fortune` | `0x14b868d41cbf2b96` | class=muscle_classics_sedans (batchlod verified) |
| `gauntlet4` | `0x1e4c5b339626c217` | class=muscle_classics_sedans (batchlod verified) |
| `gauntlet5` | `0x89a0fb6c8537830e` | class=muscle_classics_sedans (batchlod verified) |
| `hemming` | `0x743d62fabe07d567` | class=muscle_classics_sedans (batchlod verified) |
| `hermes` | `0xd15b07ba93b816bd` | class=muscle_classics_sedans (batchlod verified) |
| `hustler` | `0x2f81c06cc0a606b0` | class=muscle_classics_sedans (batchlod verified) |
| `impaler5` | `0xa8f68ce7e46e0d83` | class=muscle_classics_sedans (batchlod verified) |
| `impaler6` | `0x263bed25be0a4afa` | class=muscle_classics_sedans (batchlod verified) |
| `intruder` | `0xf859babfba9680c7` | class=muscle_classics_sedans (batchlod verified) |
| `manana` | `0x3ff96578a9e94cce` | class=muscle_classics_sedans (batchlod verified) |
| `meritlx` | `0xd955dff62d34d472` | class=muscle_classics_sedans (batchlod verified) |
| `phoenix` | `0x7d409a35dad5745b` | class=muscle_classics_sedans (batchlod verified) |
| `picador` | `0x0bf60e4074345147` | class=muscle_classics_sedans (batchlod verified) |
| `pmp700` | `0x3907b800d6180fb1` | class=muscle_classics_sedans (batchlod verified) |
| `primo` | `0x334a71c4c0f2e29e` | class=muscle_classics_sedans (batchlod verified) |
| `ruiner` | `0xfd7543f31248ca3a` | class=muscle_classics_sedans (batchlod verified) |
| `slamvan` | `0xc5101d817a676095` | class=muscle_classics_sedans (batchlod verified) |
| `stallion` | `0x48ae8b3ad2bcf538` | class=muscle_classics_sedans (batchlod verified) |
| `stanier` | `0x72373068d9e0599e` | class=muscle_classics_sedans (batchlod verified) |
| `tao` | `0xfa7e8f53297907dc` | class=muscle_classics_sedans (batchlod verified) |
| `tulip` | `0x3d45e1e69ec09232` | class=muscle_classics_sedans (batchlod verified) |
| `tulip2` | `0x606b327520962239` | class=muscle_classics_sedans (batchlod verified) |
| `vamos` | `0x4d2a4f546914f0a4` | class=muscle_classics_sedans (batchlod verified) |
| `vigero3` | `0x30034415462a23e1` | class=muscle_classics_sedans (batchlod verified) |
| `vivanite` | `0xbcaf15c845737bdd` | class=muscle_classics_sedans (batchlod verified) |
| `voyager` | `0x2d3ad15fd56bcbc0` | class=muscle_classics_sedans (batchlod verified) |
| `willard` | `0xb30f87fe30ca5ac0` | class=muscle_classics_sedans (batchlod verified) |
| `windsor2` | `0xe35f4c932b2e9c3f` | class=muscle_classics_sedans (batchlod verified) |
| `aleutian` | `0x96ced66c211414ed` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `astron` | `0x233129ad7f008ccf` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `baller2` | `0xac66da55bed1eb5f` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `baller8` | `0x40992ee4e6b8203d` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `bandito` | `0xae4c6db4025ab2fe` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `bfinjection4` | `0xe1548070616d0eaa` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `bison` | `0x81bdc927ee9c8d03` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `bison4` | `0x6034e585c058fd02` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `bison900` | `0x9f29df31fb88898f` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `bison1800` | `0x090032e09079f6fe` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `bison3800` | `0x8f3af4a6d6096ae5` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `blade500` | `0x0af5430c4343839e` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `bobcatxl` | `0x5003005b5d442414` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `burrito` | `0x6d2e53bdc0867be1` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `caracara4x4` | `0x72ff33cb56cbafcb` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `cavalcade3` | `0xe10ec77986103679` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `contender` | `0xdeac79748cd8cb2c` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `dorado` | `0x109c27150483cb0f` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `dubsta` | `0x2e0b7176d1978a5c` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `ganado` | `0x65a46d35b8a9cfad` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `granger` | `0x1226efafee3cce80` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `gresleyxt` | `0x879e06ecbd2569e2` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `hellion` | `0xfdf0d712cd97f52c` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `journey` | `0x21d5061307a28edc` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `jubilee` | `0xdfedafe6af0544ca` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `kamacho` | `0x42dc813eb4c33611` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `landstalker2` | `0x0969e976d376e60b` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `marshall` | `0x218ed6596df2b209` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `mesa` | `0xbfb1b6cf400d352a` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `minivan` | `0xafb9906d03f76a66` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `montagne` | `0xab8a9425d879b1c4` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `montagnepu` | `0xf8725d4d916c3935` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `montagnexl` | `0xa50f1e0137dd851f` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `outlaw` | `0x047f7e807b407545` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `patriot3` | `0x4f973e5e23201eb3` | class=suvs_trucks_offroad_vans |
| `rancher` | `0xfdc2384703533c75` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `rebel` | `0xe6d023b848f1a02c` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `reblagts` | `0x98df87f7f6f8963d` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `reclaimer` | `0x2c53994d504cb073` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `reclaimerclassic` | `0x272cfea2b47c0a26` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `riata` | `0x1798b68c10f9c5d6` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `riataclassic` | `0xfd9fb6022cd2e727` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `rumpo` | `0xf1f7ff01f23fe089` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `sandking_4dr` | `0x5414b212485df7c9` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `sandkingxt` | `0x0bc314db3e5ff14f` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `speedo` | `0xfbe64412fd712ce6` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `swamp` | `0x1064ea864c37f874` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `toros` | `0xa01897a6cc17886a` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `walton` | `0xb74b3dc9ef39491e` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `xls` | `0x4baa0f622bbab2ad` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `yosemite` | `0x3a3b70bc9faedee9` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `yosemite1500` | `0x896c98e9e590c2eb` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `youga2` | `0x9694ffec76339500` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `yougaxl` | `0x96e180fbd7265f71` | class=suvs_trucks_offroad_vans (batchlod verified) |
| `avarus` | `0x94a0ad092c470c9d` | class=bikes_cycles_quads (batchlod verified) |
| `blazer4` | `0xf72d33977c9e3bbb` | class=bikes_cycles_quads (batchlod verified) |
| `bmx` | `0x70d54e4d43616bcb` | class=bikes_cycles_quads (batchlod verified) |
| `carbonrs` | `0x736d06980a834213` | class=bikes_cycles_quads (batchlod verified) |
| `cliffhanger` | `0x0664e3ecef2012c2` | class=bikes_cycles_quads (batchlod verified) |
| `cruiser` | `0xc90b5928e300da7f` | class=bikes_cycles_quads (batchlod verified) |
| `double` | `0xbbe573f0b7da49a8` | class=bikes_cycles_quads (batchlod verified) |
| `enduro` | `0xc63881012176a9d4` | class=bikes_cycles_quads (batchlod verified) |
| `esskey` | `0x87b6c9b709dd0b2f` | class=bikes_cycles_quads (batchlod verified) |
| `fcr` | `0xc7f646cd87f9a2f4` | class=bikes_cycles_quads (batchlod verified) |
| `lectro` | `0x3e6c5cf47eb6609d` | class=bikes_cycles_quads (batchlod verified) |
| `manchez` | `0x502184dcceadec47` | class=bikes_cycles_quads (batchlod verified) |
| `mb210` | `0x449a8943a9da8b26` | class=bikes_cycles_quads (batchlod verified) |
| `mobilityscooter` | `0x3cbd42c50f146e14` | class=bikes_cycles_quads (batchlod verified) |
| `nightblade2` | `0xa31effe428b7274c` | class=bikes_cycles_quads (batchlod verified) |
| `sanchez` | `0x10d323d555ac74db` | class=bikes_cycles_quads (batchlod verified) |
| `scorcher` | `0xb8a9409bd69c586c` | class=bikes_cycles_quads (batchlod verified) |
| `tribike` | `0xc6886898e7aae4af` | class=bikes_cycles_quads (batchlod verified) |
| `verus` | `0x4b82320cc5293143` | class=bikes_cycles_quads (batchlod verified) |
| `zombieb` | `0xabc6a0af403d7b74` | class=bikes_cycles_quads (batchlod verified) |
| `ambulance` | `0x3b0670bea7102573` | class=emergency_military (batchlod verified) |
| `ambulance2` | `0x4987c27afc041e6d` | class=emergency_military (batchlod verified) |
| `apc` | `0x3e44c05a19e2ebbd` | class=emergency_military (batchlod verified) |
| `coastguard` | `0x12ad0beccb5de87c` | class=emergency_military (batchlod verified) |
| `firetruk2` | `0x9f174535f0776a5b` | class=emergency_military (batchlod verified) |
| `polmav` | `0x58fc7079f9a30aba` | class=emergency_military (batchlod verified) |
| `rhino` | `0x833f7939ecb6a4e3` | class=emergency_military (batchlod verified) |
| `riot` | `0x0bb9fdefc4bde3db` | class=emergency_military (batchlod verified) |
| `stockade` | `0xbd6121ad56729dc4` | class=emergency_military (batchlod verified) |
| `buzzard` | `0x964e35f77d2e6f77` | class=aircraft (batchlod verified) |
| `cargobob` | `0x27169b29eb40b641` | class=aircraft (batchlod verified) |
| `dodo` | `0xafbe251620daf34d` | class=aircraft (batchlod verified) |
| `duster` | `0xa44599a225b944ee` | class=aircraft (batchlod verified) |
| `duster2` | `0x01707a893e970344` | class=aircraft (batchlod verified) |
| `grouse` | `0xd9b8ece077b55d68` | class=aircraft (batchlod verified) |
| `jet` | `0x719e595bd68e4625` | class=aircraft |
| `jet2` | `0xc4b9356855245200` | class=aircraft |
| `lazer` | `0x6c0088be0b1440a1` | class=aircraft (batchlod verified) |
| `mallard` | `0xf9c61f0e90752bed` | class=aircraft (batchlod verified) |
| `mammatus` | `0x67a1cbfe0addfd54` | class=aircraft (batchlod verified) |
| `maverick` | `0x7261f9eaa39b720e` | class=aircraft |
| `nimbus` | `0xe083106878133705` | class=aircraft (batchlod verified) |
| `seasparrow` | `0xa71a14de62abc578` | class=aircraft (batchlod verified) |
| `shamal` | `0xa12d0adfb58e0bc1` | class=aircraft (batchlod verified) |
| `supervolito` | `0x1b71d2901009eb57` | class=aircraft (batchlod verified) |
| `swift` | `0x82db2b6c2c21a79a` | class=aircraft (batchlod verified) |
| `valkyrie` | `0x8be72b3190f3264e` | class=aircraft (batchlod verified) |
| `volatus` | `0xd1ac77f0e14dbc67` | class=aircraft (batchlod verified) |
| `dinghy` | `0xca0d7cd291657c2a` | class=boats_watercraft (batchlod verified) |
| `kayak` | `0x590417b30b283c70` | class=boats_watercraft (batchlod verified) |
| `marquis` | `0xbacefd457e065833` | class=boats_watercraft (batchlod verified) |
| `pontoon` | `0x786497c08fd081f8` | class=boats_watercraft (batchlod verified) |
| `seacab` | `0x00408eadca42bef4` | class=boats_watercraft (batchlod verified) |
| `seashark` | `0x22e9ae3cd4dc5eff` | class=boats_watercraft (batchlod verified) |
| `squalo` | `0x1894b0c683e7e218` | class=boats_watercraft (batchlod verified) |
| `airbus` | `0xeebae6ad3830e800` | class=commercial_service_industrial_rail (batchlod verified) |
| `airtug` | `0xf5ccdb992ca0bfd0` | class=commercial_service_industrial_rail (batchlod verified) |
| `baletrailer` | `0x36a5593334cf0b3a` | class=commercial_service_industrial_rail (batchlod verified) |
| `benson` | `0xb1aabbe379e6c06b` | class=commercial_service_industrial_rail (batchlod verified) |
| `biff` | `0xddef8843112b2f92` | class=commercial_service_industrial_rail (batchlod verified) |
| `boxville` | `0xefbde46d13a6e565` | class=commercial_service_industrial_rail |
| `bulldozer` | `0xdb4399e43a1c19de` | class=commercial_service_industrial_rail (batchlod verified) |
| `bus2` | `0x684a6b97b6b0ac27` | class=commercial_service_industrial_rail (batchlod verified) |
| `caddy` | `0x7859cdc26928ce2d` | class=commercial_service_industrial_rail (batchlod verified) |
| `caddy2` | `0xb961de72c18edf77` | class=commercial_service_industrial_rail (batchlod verified) |
| `coach` | `0x49bcb0cd2d5cee43` | class=commercial_service_industrial_rail (batchlod verified) |
| `crane` | `0xf93024c990fa5bee` | class=commercial_service_industrial_rail (batchlod verified) |
| `digger` | `0xc5d7b9cd1ca9d5de` | class=commercial_service_industrial_rail (batchlod verified) |
| `dump` | `0x14a504b2366c4081` | class=commercial_service_industrial_rail (batchlod verified) |
| `forklift` | `0x1e24e10baa8f013a` | class=commercial_service_industrial_rail (batchlod verified) |
| `freight` | `0x9c1ef98e53d915cf` | class=commercial_service_industrial_rail (batchlod verified) |
| `freightcar` | `0x9d6ce81487aafe39` | class=commercial_service_industrial_rail (batchlod verified) |
| `freightgrain` | `0x64784d26585b4c19` | class=commercial_service_industrial_rail (batchlod verified) |
| `freighttrailer` | `0x1d8b67fc5923e749` | class=commercial_service_industrial_rail (batchlod verified) |
| `graintrailer` | `0xe629c6719a92536f` | class=commercial_service_industrial_rail (batchlod verified) |
| `hauler` | `0xa2d98d0bff75babb` | class=commercial_service_industrial_rail (batchlod verified) |
| `metrotrain2` | `0x0d9ca116d9c1b64a` | class=commercial_service_industrial_rail (batchlod verified) |
| `mule` | `0x2e5f37f8732e594f` | class=commercial_service_industrial_rail (batchlod verified) |
| `packer` | `0xd9dfb2a33dcc6cd0` | class=commercial_service_industrial_rail (batchlod verified) |
| `phantom3` | `0xefa16c1fc306c197` | class=commercial_service_industrial_rail |
| `rentalbus` | `0x8fdcf2bd589c7ca0` | class=commercial_service_industrial_rail (batchlod verified) |
| `ripley` | `0x61e7a0a5901b7f5c` | class=commercial_service_industrial_rail (batchlod verified) |
| `rubble` | `0xa8e5b3b75595f855` | class=commercial_service_industrial_rail (batchlod verified) |
| `sprayer` | `0x87b4c6dc5b0f23ae` | class=commercial_service_industrial_rail (batchlod verified) |
| `taco` | `0x17cbd2686317a450` | class=commercial_service_industrial_rail (batchlod verified) |
| `tankercar` | `0xdded95fd84dec483` | class=commercial_service_industrial_rail (batchlod verified) |
| `tiptruck` | `0x81641535832fbd74` | class=commercial_service_industrial_rail (batchlod verified) |
| `towtruck` | `0x3f0d910b190db6fc` | class=commercial_service_industrial_rail (batchlod verified) |
| `tractor2` | `0x384976e3228fb145` | class=commercial_service_industrial_rail (batchlod verified) |
| `trailerbox` | `0x8ab3b730a31fa764` | class=commercial_service_industrial_rail (batchlod verified) |
| `trailercar` | `0x1ae7fb9402b19c09` | class=commercial_service_industrial_rail (batchlod verified) |
| `trailers` | `0xfe29572e616c25ad` | class=commercial_service_industrial_rail (batchlod verified) |
| `trailersmall` | `0x7d26acdbd3bcb481` | class=commercial_service_industrial_rail (batchlod verified) |
| `train` | `0xb93e52d4dd9036ff` | class=commercial_service_industrial_rail (batchlod verified) |
| `wastelander` | `0x37bbc46694970469` | class=commercial_service_industrial_rail (batchlod verified) |

## Protagonists: Jason & Lucia (`protagonists.h`)

| SDK Constant | Value | Notes |
|---|---|---|
| `G6_CHAR_JASON_JOAAT` | `0x257E5BAC` |  |
| `G6_CHAR_LUCIA_JOAAT` | `0x2FE5AF54` |  |
| `G6_MODEL_JASON` | `0xFBF1DAE41545B75D` | Live-verified ArchetypeMap |
| `G6_MODEL_LUCIA` | `0x6B13B6B43F959856` | Live-verified ArchetypeMap |

## Weapon Wheel Groups & 32-bit Weapon Hashes (`weapons.h`)

Weapon natives take these 32-bit JOAAT hashes, not the 64-bit `G6_WPN_*` prop models in `models.h`. `G6_WPN_HASH_SPEARGUN` (`0x9C7767FE`) was live-verified in `CItemInfo` on PS5; other `G6_WPN_HASH_*` values are code-referenced constants.

| SDK Constant | Value | Notes |
|---|---|---|
| `G6_GROUP_PISTOL` | `0x18D5FA97` |  |
| `G6_GROUP_REVOLVER` | `0xBE5B8969` |  |
| `G6_GROUP_REPEATER` | `0xDC8FB3E9` |  |
| `G6_GROUP_RIFLE` | `0x39D5C192` |  |
| `G6_GROUP_SHOTGUN` | `0x33431399` |  |
| `G6_GROUP_SMG` | `0xC6E9A5C5` |  |
| `G6_GROUP_MG` | `0x451B04BC` |  |
| `G6_GROUP_SNIPER` | `0xB7BBD827` |  |
| `G6_GROUP_MELEE` | `0xD49321D4` |  |
| `G6_GROUP_THROWN` | `0x5C4C5883` |  |
| `G6_GROUP_STUNGUN` | `0x29268262` |  |
| `G6_GROUP_UNARMED` | `0xA00FC1E4` |  |
| `G6_GROUP_HEAVY` | `0xA27A4F9F` |  |
| `G6_GROUP_BOW` | `0xB5FD67CD` |  |
| `G6_GROUP_LAUNCHER` | `0x992827F7` |  |

| SDK Constant | Value | Notes |
|---|---|---|
| `G6_WPN_HASH_UNARMED` | `0xA2719263` | WEAPON_UNARMED |
| `G6_WPN_HASH_MELEE_KNIFE` | `0xDB21AC8C` | WEAPON_MELEE_KNIFE |
| `G6_WPN_HASH_FIREEXTINGUISHER` | `0x060EC506` | WEAPON_FIREEXTINGUISHER |
| `G6_WPN_HASH_PETROLCAN` | `0x34A67B97` | WEAPON_PETROLCAN |
| `G6_WPN_HASH_THROWN_FLASHBANG` | `0x19CCE48B` | WEAPON_THROWN_FLASHBANG |
| `G6_WPN_HASH_THROWN_SMOKEGRENADE` | `0x0B903927` | WEAPON_THROWN_SMOKEGRENADE |
| `G6_WPN_HASH_SNOWBALL` | `0x0787F0BB` | WEAPON_SNOWBALL |
| `G6_WPN_HASH_MINIGUN` | `0x42BF8A85` | WEAPON_MINIGUN |
| `G6_WPN_HASH_LASSO` | `0x7A8A724A` | WEAPON_LASSO |
| `G6_WPN_HASH_SPEARGUN` | `0x9C7767FE` | GROUP_LAUNCHER, model w_lr_speargun (0x66a4ce75755e9ea6) |
| `G6_WPN_HASH_LAUNCHER_01` | `0x1FEF3CBD` | GROUP_LAUNCHER (ui=9), model 0xccddbdc6e0ed4047 |
| `G6_WPN_HASH_LAUNCHER_02` | `0x7115D13A` | GROUP_LAUNCHER (ui=9), model 0x86130770c297aee1 |
| `G6_WPN_HASH_STUNGUN_01` | `0xF591E1D5` | GROUP_STUNGUN  (ui=6) |
| `G6_WPN_HASH_PISTOL_01` | `0x5875B5DC` | GROUP_PISTOL   (ui=9), model 0xe5630237f799a425 |
| `G6_WPN_HASH_PISTOL_02` | `0x63701876` | GROUP_PISTOL   (ui=9), model 0x6b23e85e456cdb5f |
| `G6_WPN_HASH_MOLOTOV` | `0x517AB3F0` | GROUP_THROWN, model w_ex_molotov_01 |
| `G6_WPN_HASH_GRENADE` | `0xC24E18BF` | GROUP_THROWN, model w_ex_grenade_01 |
| `G6_WPN_HASH_KNIFE_01` | `0x6B992EEE` | GROUP_MELEE, model w_me_knife_01 |
| `G6_WPN_HASH_MACHETE_01` | `0xED6E6008` | GROUP_MELEE, model w_me_machete_01 |
| `G6_WPN_HASH_POOL_CUE` | `0x25DCBACC` | GROUP_MELEE, model prop_am_pool_cue_01a |

| SDK Constant | Value | Notes |
|---|---|---|
| `G6_LOADOUT_PLAYER` | `0x6FCB7456` |  |
| `G6_LOADOUT_DEFAULT` | `0xAFEF2A99` |  |

## Weather Hashes (15 found in the live CWeather table)

`SET_WEATHER_TYPE` itself is static-only: no weather change has been confirmed on a PS5.

| Index | SDK Constant | Name | JOAAT Hash |
|---|---|---|---|
| `00` | `G6_WEATHER_HIGHPRESSURE` | `HIGHPRESSURE` | `0xf5a87b65` |
| `01` | `G6_WEATHER_SUNNY` | `SUNNY` | `0x614a1f91` |
| `02` | `G6_WEATHER_MISTY` | `MISTY` | `0x5974e8e5` |
| `03` | `G6_WEATHER_FOG` | `FOG` | `0xd61bde01` |
| `04` | `G6_WEATHER_CLOUDS` | `CLOUDS` | `0x30fdaf5c` |
| `05` | `G6_WEATHER_OVERCAST` | `OVERCAST` | `0xbb898d2d` |
| `06` | `G6_WEATHER_OVERCASTDARK` | `OVERCASTDARK` | `0x19d4f1d9` |
| `07` | `G6_WEATHER_DRIZZLE` | `DRIZZLE` | `0x995c7f44` |
| `08` | `G6_WEATHER_RAIN` | `RAIN` | `0x54a69840` |
| `09` | `G6_WEATHER_THUNDER` | `THUNDER` | `0xb677829f` |
| `10` | `G6_WEATHER_THUNDERSTORM` | `THUNDERSTORM` | `0x7c1c4a13` |
| `11` | `G6_WEATHER_HURRICANE` | `HURRICANE` | `0x320d0951` |
| `12` | `G6_WEATHER_SHOWER` | `SHOWER` | `0xe72679d5` |
| `13` | `G6_WEATHER_HAIL` | `HAIL` | `0x75a9e268` |
| `14` | `G6_WEATHER_SANDSTORM` | `SANDSTORM` | `0xb17f6111` |

## Animation Frame Filters (`player` = `0x6f0783f5`)

| Filter Name | JOAAT Hash | Notes |
|---|---|---|
| `UpperBodyFeathered_Filter` | `0x0fcdd409` | Best both-arms upper-body filter (feathered spine + allows walking) |
| `UpperBodyFeathered_NoLeftArm_Filter` | `0x449d712c` | Upper-body + right arm only (left arm stays free) |
| `UpperBodyFeathered_NoRightArm_Filter` | `0x7320b763` | Upper-body + left arm only (right arm stays free) |
| `UpperBody_Filter` | `0x35b1d869` | Rigid both-arms upper-body filter |
| `BONEMASK_UPPERONLY` | `0xd89921ae` | Classic upper-body bonemask |
| `BONEMASK_ARMONLY_R` | `0xe0d61cdc` | Right arm only |
| `BONEMASK_ARMONLY_L` | `0x67b52a94` | Left arm only (compatible with cellphone right-hand hold!) |
| `BONEMASK_BODYONLY` | `0x55675614` | Torso/body only |
| `BONEMASK_ALL` | `0x0540bb62` | Full-body unfiltered (same as 0) |
| `RightArm_NoSpine_Filter` | `0x72bc0f25` | Right arm without spine feathering |
| `LeftArm_NoSpine_Filter` | `0x154d00f2` | Left arm without spine feathering |
| `HeadAndNeckOnly_Filter` | `0x790d74a2` | Head and neck only |
| `LegsOnly_Filter` | `0xcf7c3b18` | Lower body / legs only |
| `NoMover_Filter` | `0x30dfe311` | Excludes mover bone |
| `Root_Filter` | `0x16fcaafa` | Root only |
| `Null_Filter` | `0x9746f072` | Empty filter |

## Core Skeleton Bones (43 curated)

Names and hashes come from static analysis. `FACIAL_*` hashes match the `FACIAL_C_*` names below, not the shortened macro names in `bones.h`.

| Bone Name | JOAAT Hash | Group |
|---|---|---|
| `SKEL_ROOT` | `0x6686685c` | `core` |
| `SKEL_Pelvis` | `0x8133de19` | `core` |
| `SKEL_Spine_Root` | `0x9e0fb7af` | `spine` |
| `SKEL_Spine0` | `0x41e5d6a1` | `spine` |
| `SKEL_Spine1` | `0xe07293b0` | `spine` |
| `SKEL_Spine2` | `0xf242374f` | `spine` |
| `SKEL_Spine3` | `0x2b3fa955` | `spine` |
| `SKEL_Spine4` | `0xfa0cc6e4` | `spine` |
| `SKEL_Spine5` | `0xa54d1d66` | `spine` |
| `SKEL_Spine6` | `0xa78f21ea` | `spine` |
| `SKEL_Neck0` | `0x216b0232` | `head` |
| `SKEL_Neck1` | `0x5f057d66` | `head` |
| `SKEL_Neck2` | `0x4f97de8b` | `head` |
| `SKEL_Head` | `0x34c53e77` | `head` |
| `SKEL_Jaw` | `0x6ffc153c` | `head` |
| `SKEL_L_Clavicle` | `0xfb61fbb5` | `left_arm` |
| `SKEL_L_UpperArm` | `0x3363e579` | `left_arm` |
| `SKEL_L_Forearm` | `0x052ea8fa` | `left_arm` |
| `SKEL_L_Hand` | `0xa49bbd43` | `left_arm` |
| `SKEL_R_Clavicle` | `0xb13045dc` | `right_arm` |
| `SKEL_R_UpperArm` | `0x0295d8f8` | `right_arm` |
| `SKEL_R_Forearm` | `0xb409b89d` | `right_arm` |
| `SKEL_R_Hand` | `0xb35aba83` | `right_arm` |
| `SKEL_L_Thigh` | `0x3314f242` | `left_leg` |
| `SKEL_L_Calf` | `0xaf6f89c0` | `left_leg` |
| `SKEL_L_Foot` | `0x3ec3bb37` | `left_leg` |
| `SKEL_L_Toe0` | `0x7e92b994` | `left_leg` |
| `SKEL_R_Thigh` | `0x364e7f26` | `right_leg` |
| `SKEL_R_Calf` | `0xd1bd2d01` | `right_leg` |
| `SKEL_R_Foot` | `0xafce3373` | `right_leg` |
| `SKEL_R_Toe0` | `0xc5ae0503` | `right_leg` |
| `PH_R_Hand` | `0x81d2d8be` | `prop_helper` |
| `PH_L_Hand` | `0x3331f5d7` | `prop_helper` |
| `PH_R_Foot` | `0xb0cf01c3` | `prop_helper` |
| `PH_L_Foot` | `0xbad1f873` | `prop_helper` |
| `PH_Jaw` | `0x541efb7d` | `prop_helper` |
| `IK_R_Hand` | `0x04666f78` | `ik` |
| `IK_L_Hand` | `0xb14f571a` | `ik` |
| `IK_R_Foot` | `0x0e3e181a` | `ik` |
| `IK_L_Foot` | `0x8801c767` | `ik` |
| `FACIAL_C_FacialRoot` | `0x54532d85` | `facial` |
| `FACIAL_C_Chin` | `0x68b20ca6` | `facial` |
| `FACIAL_C_Nose` | `0xc0aeae8f` | `facial` |

## Memory Budget Summary

- **Catalogued boot-only `.ctors` code caves:** `234.45` KiB (`240,080` bytes, static analysis). Tier B is call-free and branch-free, but partial: B03, B04 and B05 stop inside their constructor and leave a tail; B01, B02 and B06 begin mid-constructor. Not ret-ended. Unreachable after boot.
- **RW memory:** `496 KiB` static `.bss` range (`0x0E068000..0x0E0E4000`) inside the coredump scratch buffer (`256 KiB` plugin arena + `16 KiB` Settings UI/G6SB + `8 KiB` Hub v7 state at `0x0E0AC000..0x0E0AE000`). No direct code references were found, but the crash handler reads that buffer: do not submit crash reports.
- **Loader capacity:** Hub (`16 KiB` XOM + `8 KiB` RW + `16 KiB` Settings UI/G6SB) + 16 plugin slots (`180 KiB` XOM + `256 KiB` RW). Up to 14 plugins have been built and tested together.
