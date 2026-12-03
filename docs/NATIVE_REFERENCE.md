# GTA VI RAGE 9 Native & Engine Global Reference

> **Build:** `PPSA38500 v01.002.001`  
> **Auto-generated** from `database/natives_verified.json`, `database/weather_types.json` & `include/gta6/*.h` via `tools/gta6_docgen.py`. Do not edit by hand.

## Calling Convention Summary

| Property | Value |
|---|---|
| Context Register | `rdi` (`{ void *args @ +0x00; void *ret @ +0x08; int32_t argc @ +0x10 }`) |
| Entity Handle Width | **16 bytes** (`{ uint64_t lo, hi; }`) |
| Vector3 Slot Width | **16 bytes** (`float[4]`, 16-byte return buffer required) |
| Angles / Headings Unit | **RADIANS** (`[0, 2*pi]`) |
| `TASK_SCRIPTED_ANIMATION` Blend | **SECONDS** (e.g. `0.25f`) |
| Script Mutex RVA | `0x0e6b6f10` (call natives on the script thread) |

## How Far to Trust This Table

- **Names:** Native names are behavioral estimates from disassembly. The native hash function is unknown, so no name is proved by hash.
- **Live tested:** true only where the native was run on a PS5 (FW 11.60) and its effect observed: Type 1 toast post/clear/dismiss through the Hub, and the natives called by the standalone money-spread payload. false means static disassembly only.
- **Warning:** Do not call directly: the native binds a RAGE script promise.
- **Caution:** Safe only under the stated precondition (found by static audit; not reproduced on a PS5).
- **Coverage:** 186 documented behavioral entries out of 6,828 dumped handlers (natives_ppsa38500_01002001.json).

## Natives Unsafe to Call Directly

- **`CREATE_VEHICLE` (`0x06d98bf0`):** Do NOT call CREATE_VEHICLE (0x06D98BF0) directly with prom_arg1 = 0: requires a RAGE script promise (call 0x032db970 at +0x7d) and crashes inside 0x032dc110. Use g6_create_vehicle() / g6_create_vehicle_raw() which call direct engine helper 0x06DDD370 instead (live-tested on PS5 via vehicle_spawner.g6mod).
- **`GIVE_WEAPON_TO_PED` (`0x06d860f0`):** Constructs a RAGE script promise (call 0x032db970 at 0x06d866e1). Use g6_give_weapon_direct() in weapons.h which calls promise-free AddWeaponToInventory (0x03914BF0) instead.
- **`LAUNCH_UIAPP_BY_HASH` (`0x06d5ea60`):** Also constructs a RAGE script promise (call 0x032db970 at 0x06d5eac7), found by disassembly. Not live-tested; treat as unsafe to call directly with zeroed promise arguments.
- **`CREATE_PED` (`0x06ce3dc0`):** DO NOT CALL DIRECTLY: binds a RAGE script promise; use g6_create_ped() direct engine helper!

## Natives With Preconditions

Found by static audit. Not reproduced on a PS5.

- **`GET_CLOSEST_OBJECT_OF_TYPE` (`0x06c19a60`):** Hard-codes exclude-mission-entities=1 (0x06e2d080 rejects any entity with (ent+0xCC & 0x3FFFFF) != 0x3FFFFF), so it never returns script-spawned / create_object_raw objects; scan G6_POOL_OBJECT_RVA via g6_pool_for_each() instead.
- **`DELETE_ENTITY` (`0x06b6ca10`):** Not unconditional: it matches the running script's id against a table and does nothing if that id is absent (0x06B6CA63..0x06B6CA95).
- **`TASK_COMBAT_PED` (`0x06d1bf30`):** A null ped handle is not harmless: if a task sequence is open, 0x030584D0 appends the task to it. Check the ped first.
- **`SET_FIRST_PERSON_MODE` (`0x06b189b0`):** Needs the camera metadata map (0x0D827360) loaded with key 0x2B95EA5E; a failed lookup leaves index 0xFFFFFFFF, which is then used for an out-of-bounds read.
- **`IS_FIRST_PERSON_MODE_ACTIVE` (`0x06b1d160`):** Needs the camera metadata map (0x0D827360) loaded with key 0x2B95EA5E; a failed lookup leaves index 0xFFFFFFFF, which is then used for an out-of-bounds read.
- **`FORCE_FIRST_PERSON_CAMERA` (`0x06b1bd30`):** Needs the camera metadata map (0x0D827360) loaded with key 0x2B95EA5E; a failed lookup leaves index 0xFFFFFFFF, which is then used for an out-of-bounds read. Same lookup; the rest of this native was not fully traced.
- **`IS_WAYPOINT_ACTIVE` (`0x06d15650`):** Reads [0x0AFAB588]+0x2E without a NULL test. Call only with Story Mode loaded.
- **`GET_PREV_WEATHER_TYPE_HASH_NAME` (`0x06bc7f00`):** Reads [0x0D796A38] without a NULL test. Call only with Story Mode loaded.
- **`GET_NEXT_WEATHER_TYPE_HASH_NAME` (`0x06bc7ea0`):** Reads [0x0D796A38] without a NULL test. Call only with Story Mode loaded.
- **`TASK_TURN_PED_TO_FACE_ENTITY` (`0x06d2dbc0`):** A null ped handle is not harmless: if a task sequence is open, 0x030584D0 appends the task to it. Check the ped first.
- **`TASK_LOOK_AT_ENTITY` (`0x06d3c3f0`):** A null ped handle is not harmless: if a task sequence is open, 0x030584D0 appends the task to it. Check the ped first.
- **`TASK_HANDS_UP` (`0x06d1cbf0`):** A null ped handle is not harmless: if a task sequence is open, 0x030584D0 appends the task to it. Check the ped first.
- **`TASK_SMART_FLEE_COORD` (`0x06d3ee10`):** A null ped handle is not harmless: if a task sequence is open, 0x030584D0 appends the task to it. Check the ped first.
- **`GET_OTHER_PROTAGONIST` (`0x06c7c390`):** Reads [0x0DCEC720]+0x20 without a NULL test. Call only with Story Mode loaded.
- **`GET_CHARACTER_HASH` (`0x06caf400`):** Needs a non-NULL duo manager: 0x01642400 reads [0x0C31F340]+0x148 with no NULL test.
- **`UI_PROMPT_REG_BEGIN` (`0x06c8d920`):** Needs a running RAGE script with a valid script handler: the handler lookup 0x028D14D0 can return NULL and the result is locked at +0x80 without a test (call at 0x06C8D9E7). The prompt belongs to whichever game script ticked that frame and can be cleaned up with it.
- **`FREEZE_ENTITY_POSITION` (`0x06b641e0`):** Static disassembly only; test on non-player entities before wide use.

## Documented Natives (186 Total — 24 live-tested, 162 static disassembly; names are behavioral)

### `PLAYER` (4)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `PLAYER_PED_ID` | `0x06c7c1d0` | `0x6471f11ff69d8a77` | none | `handle16` | Yes |
| `GET_PLAYER_PED` | `0x06c7c270` | `0x2dfe46c8d8a0daa1` | i32 playerIdx (0 or 0xFF) | `handle16` | Static |
| `GET_TARGET_ENTITY` | `0x06c83f00` | `0xf4f4e615d069188d` | u64[2] zero | `handle16` | Yes |
| `GET_INTERACT_TARGET` | `0x06c87290` | `0xc60b3730990c83e4` | { u64 idx; handle16 *out } | `bool` | Static |

### `DUO` (6)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `GET_OTHER_PROTAGONIST` | `0x06c7c390` | `0xda47d31e9be29968` | none | `handle16 partner ped` | Static (precondition, see above) |
| `GET_CHARACTER_HASH` | `0x06caf400` | `0x2169896e21509c68` | handle16 ped | `u32 (Jason 0x257E5BAC, Lucia 0x2FE5AF54) or 0` | Static (precondition, see above) |
| `GET_DUO_FLAG` | `0x06c7c4f0` |  | none | `u8` | Static |
| `APPLY_DUO_EVENT` | `0x06cade50` | `0x47843b2f01e68d8c` | u32 eventHash, i32 delta | `void` | Static |
| `APPLY_DUO_EVENT_2` | `0x06caea90` | `0x7242767019b55a14` | u32 eventHash | `void` | Static |
| `CLEAR_DUO_METER_MIN` | `0x06caf360` |  | none | `void` | Static |

### `GROUP` (2)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `IS_PED_IN_GROUP` | `0x06c33c50` | `0xb35bdc5ed8786cf9` | handle16 ped | `bool` | Static |
| `ARE_PEDS_IN_SAME_GROUP` | `0x06c33f00` | `0xab7822dc01a10f2d` | handle16 a, handle16 b | `bool` | Static |

### `WANTED` (3)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `LAW_SET_WANTED_LEVEL` | `0x06bbbea0` | `0x11dc91e6d75b42d3` | i32 stars (0..6; 0 clears!) | `void` | Static |
| `LAW_GET_WANTED_LEVEL` | `0x06bbbb20` | `0x1d4867b52fb3052e` | none | `i32 stars (0..6)` | Static |
| `LAW_SET_WANTED_SCORE` | `0x06bbbf00` | `0xea51341d15921f32` | i32 score | `void` | Static |

### `ENTITY` (38)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `GET_ENTITY_COORDS` | `0x06b5d2e0` | `0x6c660bb25792a0f9` | handle16 ent, i32 flag | `vec16 (16B buffer required!)` | Static |
| `SET_ENTITY_COORDS` | `0x06b5e540` |  | handle16 ent, vec16 pos, i32 a,b,c,d, f32 f (z<=-200 snaps to ground) | `void` | Static |
| `SET_ENTITY_COORDS_AND_HEADING` | `0x06b6c720` | `0x41ed1695dfc41002` | handle16 ent, vec16 pos, f32 rad, i32 a,b, f32 f | `void` | Static |
| `GET_ENTITY_HEADING` | `0x06b5eaf0` | `0x91d0aaf83dcf226a` | handle16 ent | `f32 radians` | Static |
| `SET_ENTITY_HEADING` | `0x06b5fa60` | `0xba3b9ae430d463f9` | handle16 ent, f32 rad | `void` | Static |
| `GET_ENTITY_ROTATION` | `0x06b60530` | `0x3cd34b701f635079` | handle16 ent, i32 order | `vec16 (16B!)` | Static |
| `ATTACH_ENTITY_TO_ENTITY` | `0x06b63bb0` | `0x54f86920946442c7` | g6_attach_args_t (0x70 B, rot in radians!) | `void` | Yes |
| `DETACH_ENTITY` | `0x06b5b310` | `0x4071352c9b321629` | handle16 ent, u64 dyn, u64 col | `void` | Yes |
| `DELETE_ENTITY` | `0x06b6ca10` | `0x18df83e9a16b15f6` | handle16 ent | `void` | Yes (precondition, see above) |
| `SET_ENTITY_HEALTH` | `0x06b5e690` | `0x742054ea53d89812` | handle16 ent, i32 hp, handle16 instigator, i32 p3, p4 | `void` | Static |
| `GET_ENTITY_HEALTH` | `0x06b5d3f0` | `0x158c3f087dc97878` | handle16 ent | `i32` | Static |
| `GET_ENTITY_MAX_HEALTH` | `0x06b62670` | `0x92e8f3c3ea28a89f` | handle16 ent | `i32` | Static |
| `IS_ENTITY_DEAD` | `0x06b68e40` | `0x3c9102249e6ebdf6` | handle16 ent | `bool` | Static |
| `GET_ENTITY_FORWARD_VECTOR` | `0x06b67370` | `0xa44f6468dbed263f` | handle16 ent | `vec16 (16B!)` | Static |
| `SET_ENTITY_COORDS_NO_OFFSET` | `0x06b69ae0` | `0x53e25c7adc65ccae` | handle16 ent, vec16 pos, i32 x,y,z, f32 p | `void` | Static |
| `SET_ENTITY_FLAG_BIT11` | `0x06b71ba0` | `0x2203b2465619270d` | handle16 ent, bool toggle ([ent+0xEC] bit 11 invincible cand) | `void` | Static |
| `IS_ENTITY_A_PED` | `0x06b5b4f0` | `0xd225b15a307e896e` | handle16 ent | `bool` | Static |
| `IS_ENTITY_A_VEHICLE` | `0x06b5edb0` | `0xa03313b33c26950b` | handle16 ent | `bool` | Static |
| `IS_ENTITY_AN_OBJECT` | `0x06b5ee70` | `0x5c8a0210f5d85ab9` | handle16 ent | `bool` | Static |
| `GET_ENTITY_TYPE` | `0x06b5ba70` | `0x5b994b1f68096953` | handle16 ent | `i32 (2=veh, 3=ped, 4=obj)` | Static |
| `GET_ENTITY_HEIGHT_ABOVE_GROUND` | `0x06b6cd60` | `0x5f709c16f2c4a451` | handle16 ent, i32 flag | `f32` | Static |
| `DOES_ENTITY_EXIST` | `0x06b5d230` | `0xd1f0e9882bd42914` | handle16 ent | `bool` | Static |
| `GET_ENTITY_MODEL` | `0x06b5c1a0` | `0x6def2c9a2589560c` | handle16 ent | `u64 murmur64` | Static |
| `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS` | `0x06b73dc0` | `0x4f1ed7b7e7660cd7` | handle16 ent, vec16 off | `vec16` | Static |
| `GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS` | `0x06b75f90` | `0xd3651963b68394e5` | handle16 ent, vec16 worldPos | `vec16` | Static |
| `FREEZE_ENTITY_POSITION` | `0x06b641e0` | `0x294e68ab82610485` | handle16 ent, bool freeze | `void` | Static (precondition, see above) |
| `SET_ENTITY_INVINCIBLE` | `0x06b63a70` | `0x3bd903475a3c78c9` | handle16 ent, bool inv | `void` | Static |
| `SET_ENTITY_CAN_BE_DAMAGED` | `0x06b65820` | `0x46f179e0f2f92add` | handle16 ent, bool canDmg | `void` | Static |
| `GET_ENTITY_CAN_BE_DAMAGED` | `0x06b64fb0` | `0x0d0ffa028a20618c` | handle16 ent | `bool` | Static |
| `SET_ENTITY_ONLY_DAMAGED_BY_PLAYER` | `0x06b70d20` | `0xcf6a2bcfb8ca6797` | handle16 ent, bool onlyPly | `void` | Static |
| `SET_ENTITY_VISIBLE` | `0x06b60110` | `0x37b27ed0e86b4b03` | handle16 ent, bool vis | `void` | Yes |
| `IS_ENTITY_VISIBLE` | `0x06b5e3a0` | `0x805bfb3500369134` | handle16 ent | `bool` | Static |
| `SET_ENTITY_COLLISION` | `0x06b76c60` | `0xb7ec78a51fa7f137` | handle16 ent, bool col, bool keepPhys | `void` | Yes |
| `SET_ENTITY_ALPHA` | `0x06b5ca20` | `0xe2618458f20896d4` | handle16 ent, i32 alpha, bool skin | `void` | Static |
| `GET_ENTITY_ALPHA` | `0x06b5c0c0` | `0xb050d415e44afe9d` | handle16 ent | `i32` | Static |
| `RESET_ENTITY_ALPHA` | `0x06b5f860` | `0xb88626548bb4610b` | handle16 ent | `void` | Static |
| `IS_ENTITY_ATTACHED` | `0x06b67140` | `0x5650e9b5dfb780f2` | handle16 ent | `bool` | Static |
| `SET_ENTITY_AS_NO_LONGER_NEEDED` | `0x06b6c5e0` | `0xc9ab631cda6a22bd` | handle16 *entPtr | `void` | Static |

### `PHYSICS` (2)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `APPLY_FORCE_TO_ENTITY` | `0x06b61e40` | `0xccc0f63b0ea170a2` | handle16 ent, i32 forceType (1=velocity impulse), vec4 force, vec4 offset, i32 bone, bool isDirRel, bool ignoreUp, bool isMassIndep, bool isHighDetail, bool scaleByTime *Live-verified flag combo on PS5 FW 11.60: bone=0, isDirRel=0, ignoreUp=0, isMassIndep=1, isHighDetail=0, scaleByTime=1.* | `void` | Yes |
| `SET_ENTITY_VELOCITY` | `0x06b61490` | `0x91692e90e3664484` | handle16 ent, vec16 vel | `void` | Static |

### `PED` (5)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `GET_PED_BONE_INDEX` | `0x06c3c5b0` | `0x41a551cec0bd72f7` | handle16 ped, u32 boneJoaat | `i32 boneIdx` | Yes |
| `IS_PED_ON_FOOT` | `0x06c35ed0` | `0x4c80a64dfe011982` | handle16 ped | `bool` | Static |
| `GET_PED_MAX_HEALTH` | `0x06c3c8e0` | `0x17cdb10cb8ff5be9` | handle16 ped | `i32` | Static |
| `DELETE_PED` | `0x06c33b20` | `0x066c9a3a33f10ebf` | handle16 *pedPtr | `void` | Static |
| `CREATE_PED` | `0x06ce3dc0` | `0xde519674cf96b70d` | i32 pedType, u64 modelHash, vec16 pos, f32 heading, bool net, bool scHost | `handle16` | Static (**unsafe directly**, see above) |

### `VEHICLE` (10)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `GET_VEHICLE_PED_IS_IN` | `0x06aeeb50` | `0xe5d157829f6b52fe` | handle16 ped, i32 includeLast | `handle16 veh` | Static |
| `CREATE_VEHICLE` | `0x06d98bf0` | `0xe964952958def7b3` | g6_create_vehicle_args_t (0x70 B; heading in radians; prom_arg1 @ +0x68 must be a valid script promise callback) | `requestId` | Static (**unsafe directly**, see above) |
| `SET_VEHICLE_ENGINE_ON` | `0x06d9abf0` | `0x3465d18749b305eb` | handle16 veh, bool on, bool instant, ... | `void` | Static |
| `SET_VEHICLE_FORWARD_SPEED` | `0x06da6830` | `0x60ed09180606d50b` | handle16 veh, f32 speed, i32 flag=0 | `void` | Static |
| `SET_VEHICLE_DEFORMATION_FIXED` | `0x06d9a4c0` | `0x0fd5071a3b9fcf98` | handle16 veh | `void` | Static |
| `GET_VEHICLE_PED_IS_USING` | `0x06c387d0` | `0x6042cbd2ab795862` | handle16 ped | `handle16 veh` | Static |
| `GET_VEHICLE_PED_IS_ENTERING` | `0x06c38dd0` | `0x93e1fb3064ed723c` | handle16 ped | `handle16 veh` | Static |
| `GET_PED_LAST_VEHICLE` | `0x06c3a890` | `0x1baf6545a8d34cfd` | handle16 ped | `handle16 veh` | Static |
| `GET_PLAYERS_LAST_VEHICLE` | `0x06d9f040` | `0x4696a1e656b0c1f5` | none | `handle16 veh` | Static |
| `DELETE_VEHICLE` | `0x06d92340` | `0x73b58f071df56f62` | handle16 *vehPtr | `void` | Static |

### `WEAPON` (11)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `GIVE_WEAPON_TO_PED` | `0x06d860f0` | `0xf6b90b9a3b4f8493` | handle16 ped, packed struct (hash@+0x20, ammo_mode@+0x28, ammo@+0x2c) | `async req` | Static (**unsafe directly**, see above) |
| `GET_CURRENT_PED_WEAPON` | `0x06d7d7e0` | `0x465fe2abc5781bb4` | handle16 ped, u32 *outHash, i32 slot, i32 useTarget | `bool` | Static |
| `GET_SELECTED_PED_WEAPON` | `0x06d7f860` | `0xa8fed2547bda3a0f` | handle16 ped | `u32 weaponHash` | Static |
| `SET_CURRENT_PED_WEAPON` | `0x06d7ebc0` | `0xab6883f352096d4d` | handle16 ped, u32 hash, bool equipNow, i32 slot, ... | `void` | Static |
| `HAS_PED_GOT_WEAPON` | `0x06d7e830` | `0x2bd74aad0d65e791` | handle16 ped, u32 weaponHash | `bool` | Static |
| `SET_PED_INFINITE_AMMO_CLIP` | `0x06d83800` | `0x494358be0455e1f9` | handle16 ped, bool enable | `void` | Static |
| `SET_PED_LOADOUT` | `0x06d7a0b0` | `0x338da2fb7665fb50` | handle16 ped, u32 loadoutHash, ... | `void` | Static |
| `GET_PED_INFINITE_AMMO_CLIP` | `0x06d825b0` | `0xa4b340bdb0255de6` | handle16 ped | `bool` | Static |
| `SET_PED_INFINITE_AMMO` | `0x06d7cbc0` | `0xb97496400434a90c` | handle16 ped, i32 toggle (all ammo types) | `void` | Static |
| `GET_PED_INFINITE_AMMO` | `0x06d7c2e0` | `0xba8d5afa8221d032` | handle16 ped | `bool` | Static |
| `GET_CURRENT_PED_WEAPON_ENTITY` | `0x06d8d560` | `0x650f4a03c4c6f56c` | handle16 ped, i32 attachSlot (0=primary hand, 1=off-hand) | `handle16` | Yes |

### `INVENTORY` (4)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `GET_INVENTORY_ID` | `0x06be1040` | `0x5c09919cec2dcb5d` | handle16 ped | `i64 invId or -1` | Static |
| `REMOVE_WEAPON_BY_GUID` | `0x06d7c6b0` | `0x3785b81de362c478` | i32 invId, u32[4] *guid | `i32` | Static |
| `REMOVE_ALL_PED_AMMO` | `0x06d7a600` | `0x14344debe47c3f21` | handle16 ped | `void` | Static |
| `SET_PED_AMMO_BY_TYPE` | `0x06d7a720` | `0xee189281a02e1e0f` | handle16 ped, u32 ammoHash, i32 amount, u32 reason | `void` | Static |

### `TASK` (15)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `TASK_COMBAT_PED` | `0x06d1bf30` | `0xf8453b7b0e991b7b` | handle16 ped, handle16 target, u64[4] {0,16,-1,0} | `void` | Yes (precondition, see above) |
| `CLEAR_PED_TASKS` | `0x06d2f5c0` | `0x06df28f8e8931309` | handle16 ped | `void` | Yes |
| `TASK_TURN_PED_TO_FACE_ENTITY` | `0x06d2dbc0` | `0xe43164f7a0dd6d91` | handle16 ped, handle16 target, i32 durationMs | `void` | Static (precondition, see above) |
| `TASK_LOOK_AT_ENTITY` | `0x06d3c3f0` | `0xce08ad99dbe913d0` | handle16 ped, handle16 target, i32 durMs, i32 flags, i32 prio | `void` | Static (precondition, see above) |
| `TASK_LOOK_AT_COORD` | `0x06d39ba0` | `0xf3b516b4becdc0b1` | handle16 ped, vec16 coord, i32 durMs, i32 flags, i32 prio | `void` | Static |
| `TASK_HANDS_UP` | `0x06d1cbf0` | `0x865806ef0d154ce6` | handle16 ped, i32 durMs (-1=inf), handle16 facePed, i32 tFace, i32 flags | `void` | Static (precondition, see above) |
| `TASK_SMART_FLEE_COORD` | `0x06d3ee10` | `0x9991d4f1cdd40215` | handle16 ped, vec16 coord, f32 safeDist, i32 fleeMs, ... | `void` | Static (precondition, see above) |
| `CLEAR_PED_TASKS_IMMEDIATELY` | `0x06d1db30` | `0xe9500d321e10c3ed` | handle16 ped, i32 flag | `void` | Static |
| `TASK_ENTER_VEHICLE` | `0x06aef050` | `0x4a5be6d558397ab4` | handle16 ped, handle16 veh, i32 timeoutMs, i32 seat, f32 speed, i32 flags | `void` | Static |
| `TASK_WARP_INTO_VEHICLE` | `0x06af1830` | `0xee3a097b6582f6eb` | handle16 ped, handle16 veh, i32 seat | `void` | Static |
| `TASK_LEAVE_ANY_VEHICLE` | `0x06d2d810` | `0xc090ddb8afb2ab20` | handle16 ped, i32 delayMs, i32 flags | `void` | Static |
| `TASK_WANDER_STANDARD` | `0x06d1f820` | `0x5a6d974a56fd1096` | handle16 ped | `void` | Static |
| `TASK_WANDER_IN_AREA` | `0x06d26980` | `0x5c5f0cea1fabcb93` | handle16 ped, vec16 center, f32 rad, f32 minW, f32 maxW, i32 flags | `void` | Static |
| `TASK_FOLLOW_NAV_MESH_TO_COORD` | `0x06d31290` | `0xf2d80404a37aebab` | handle16 ped, vec16 pos, u64 unused, i32 navFlags | `void` | Static |
| `TASK_GO_TO_COORD_ANY_MEANS` | `0x06d30ff0` | `0x8705c177a43bb734` | handle16 ped, vec16 pos, f32 speed, handle16 veh, u64 unused, i32 drvFlags, f32 stopRange | `void` | Static |

### `ANIM` (9)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `TASK_SCRIPTED_ANIMATION` | `0x06d3e140` | `0xb818030e885e113a` | handle16 ped, g6_scripted_anim_params_t* (0x90 B) | `void` | Yes |
| `STOP_ANIM_TASK` | `0x06d1d1c0` | `0x2bf15ff56800c95e` | handle16 ped, u32 dict, u32 clip, f32 blendOut | `void` | Yes |
| `IS_ENTITY_PLAYING_ANIM` | `0x06b63630` |  | handle16 ent, u32 dict, u32 clip, u64 flag=1 | `bool` | Yes |
| `GET_ENTITY_ANIM_CURRENT_TIME` | `0x06b6b990` | `0x61d7758c9d8adfc7` | handle16 ent, u32 dict, u32 clip, u64 flag=1 | `f32 phase 0..1` | Yes |
| `REMOVE_ANIM_DICT` | `0x06cd0d30` | `0xac5cc2b9b89cebaf` | u32 dictJoaat | `void` | Static |
| `DOES_ANIM_DICT_EXIST` | `0x06cd1830` | `0xf280eaf2ac80bb34` | u32 dictJoaat | `bool` | Static |
| `REQUEST_CLIP_SET` | `0x06cd0e60` | `0x857dfed91089ee4a` | u32 clipSetHash | `void` | Static |
| `HAS_CLIP_SET_LOADED` | `0x06cd1500` | `0x25e33c4de0dc2949` | u32 clipSetHash | `bool` | Static |
| `REMOVE_CLIP_SET` | `0x06cd0b80` | `0x1183290f7e805e4e` | u32 clipSetHash | `void` | Static |

### `OBJECT` (2)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `GET_CLOSEST_OBJECT_OF_TYPE` | `0x06c19a60` | `0xb6c9bc961ebc05dd` | 0x30 B: vec16 pos@0x00, f32 radius@0x10, u64 model@0x18, u64 (not read)@0x20, i32 (unused)@0x28 | `handle16` | Yes (precondition, see above) |
| `DELETE_OBJECT` | `0x06c17650` | `0x78dd3d9c6ce6ebd9` | handle16 *objPtr | `void` | Static |

### `STREAMING` (9)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `REQUEST_MODEL` | `0x06cd1e10` |  | u64 murmur64_model *The request is owned by whichever script ticked that frame.* | `void` | Yes |
| `HAS_MODEL_LOADED` | `0x06cd2b10` |  | u64 murmur64_model | `bool` | Yes |
| `REQUEST_ANIM_DICT` | `0x06cd12e0` | `0xcde06b4b579d5d52` | u32 joaat_dict *The request is owned by whichever script ticked that frame.* | `void` | Yes |
| `HAS_ANIM_DICT_LOADED` | `0x06cd1940` | `0xff64bf35d8009017` | u32 joaat_dict | `bool` | Yes |
| `SET_MODEL_AS_NO_LONGER_NEEDED` | `0x06cd6590` | `0xd742b065b5269106` | u64 modelHash | `void` | Static |
| `IS_MODEL_VALID` | `0x06cd16b0` | `0x8e930071290c4928` | u64 modelHash | `bool` | Static |
| `IS_MODEL_IN_CDIMAGE` | `0x06cd1c90` | `0xf848f103c6d37271` | u64 modelHash | `bool` | Static |
| `IS_MODEL_A_VEHICLE` | `0x06cd29b0` | `0xd21824f5cab09d98` | u64 modelHash | `bool` | Static |
| `IS_MODEL_A_PED` | `0x06cd2250` | `0x292e82253c0f6216` | u64 modelHash | `bool` | Static |

### `WORLD` (1)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `GET_GROUND_Z_FOR_3D_COORD` | `0x06bcfe30` | `0x9ce61954d5d63565` | vec16 pos, f32 *outZ, vec16 *outNorm | `bool hit` | Static |

### `TIME` (5)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `SET_TIME_SCALE` | `0x06bc4840` |  | f32 scale (writes 0x0abab484 -> eff 0x0abab478) | `void` | Static |
| `GET_GAME_TIMER` | `0x06bca550` |  | none | `i32 non-scaled ms` | Static |
| `GET_TIME_SCALE` | `0x06bca740` | `0xac6fa54338a21472` | none | `f32` | Static |
| `GET_FRAME_TIME` | `0x06bc4550` | `0xeb31c3c7a18dfdd6` | none | `f32 seconds` | Static |
| `GET_FRAME_COUNT` | `0x06bc4a40` | `0x030eff3e882056a7` | none | `i32` | Static |

### `CLOCK` (9)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `ADVANCE_CLOCK_TIME_TO` | `0x06b14f50` |  | i32 hour, i32 min, i32 sec (advances the day if the time is earlier) | `void` | Static |
| `ADD_TO_CLOCK_TIME` | `0x06b148f0` |  | i32 h, i32 m, i32 s | `void` | Static |
| `SET_CLOCK_DATE` | `0x06b14350` |  | i32 day (1..31), i32 month (0..11), i32 year | `void` | Static |
| `GET_CLOCK_HOURS` | `0x06b14800` |  | none | `i32` | Static |
| `GET_CLOCK_MONTH` | `0x06b14850` |  | none | `i32` | Static |
| `SET_CLOCK_TIME` | `0x06b144d0` | `0x04d21127c5ad3a60` | i32 h, i32 m, i32 s, i32 bTransition=0 (instant) | `void` | Static |
| `GET_CLOCK_MINUTES` | `0x06b14e10` | `0x47dc2440b1e9ddce` | none | `i32` | Static |
| `GET_CLOCK_SECONDS` | `0x06b14e60` | `0x9d4a0f7f49efe541` | none | `i32` | Static |
| `IS_CLOCK_PAUSED` | `0x06b148a0` |  | none | `bool` | Static |

### `WEATHER` (5)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `SET_WEATHER_TYPE` | `0x06bc52e0` | `0x01f6a4a5a6e8b0e5` | u32 weatherJoaat@0x00, i32 p1@0x08, p2@0x10, bTrans@0x18, f32 seconds@0x20, i32 p5,p6. Instant set needs p1=p2=1; a transition needs bTrans=1 and seconds > 0; otherwise the call writes nothing | `void` | Static |
| `SET_WEATHER_TYPE_OVERTIME_PERSIST` | `0x06bce180` | `0xb271e5bc174bba1f` | u32 weatherJoaat, f32 time, f32 p2 | `void` | Static |
| `SET_WEATHER_TYPE_TRANSITION` | `0x06bc57e0` | `0x5e2192a205c1c357` | u32 h1, u32 h2, f32 interp, i32 enabled | `void` | Static |
| `GET_PREV_WEATHER_TYPE_HASH_NAME` | `0x06bc7f00` | `0x4358cd16b414bd51` | none | `u32` | Static (precondition, see above) |
| `GET_NEXT_WEATHER_TYPE_HASH_NAME` | `0x06bc7ea0` | `0x09d5557caefde2c9` | none | `u32` | Static (precondition, see above) |

### `WAYPOINT` (17)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `IS_WAYPOINT_ACTIVE` | `0x06d15650` |  | none | `bool` | Static (precondition, see above) |
| `GET_WAYPOINT_COORDS` | `0x06d16cb0` | `0x3c0878c4d64cf2f8` | none | `vec16 (16B!)` | Static |
| `GET_BLIP_COORDS` | `0x06d147a0` | `0x684259fcdfe3ce68` | i32 blipHandle | `vec16 (16B!)` | Static |
| `SET_NEW_WAYPOINT` | `0x06d165a0` | `0x43d5f41aed047ff0` | f32 x, f32 y, f32 z, u16 unk (each in its own 8-byte slot: +0, +8, +16, +24) | `void` | Static |
| `CLEAR_WAYPOINT` | `0x06d14c30` |  | none | `void` | Static |
| `BLIP_ADD_FOR_COORDS` | `0x06d12f00` | `0x09692ffdaab262ac` | u32 styleHash, vec16 pos | `i32 blip` | Static |
| `BLIP_ADD_FOR_ENTITY` | `0x06d13090` | `0x2591839edc08b3d0` | u32 styleHash, handle16 ent | `i32 blip` | Static |
| `BLIP_ADD_FOR_RADIUS` | `0x06d14060` | `0x15c345efbc2ed6f4` | u32 styleHash, vec16 pos, f32 radius, i32 flag | `i32 blip` | Static |
| `REMOVE_BLIP` | `0x06d13d60` | `0xb8555ab50d3c3625` | i32 *blipPtr | `void` | Static |
| `DOES_BLIP_EXIST` | `0x06d14620` | `0xbf7f4c4e327d05e8` | i32 blip | `bool` | Static |
| `SET_BLIP_COORDS` | `0x06d14d10` | `0x5e846a0948d8f87e` | i32 blip, vec16 pos | `bool` | Static |
| `SET_BLIP_SPRITE` | `0x06d14a60` | `0xf812ada38b08b2cd` | i32 blip, u32 spriteHash, i32 flag | `void` | Static |
| `BLIP_ADD_MODIFIER` | `0x06d12b60` | `0x40e921d099d2c9b5` | i32 blip, u32 modHash | `bool` | Static |
| `BLIP_REMOVE_MODIFIER` | `0x06d14250` | `0xc2873e904fa62842` | i32 blip, u32 modHash | `bool` | Static |
| `SET_BLIP_SCALE` | `0x06d15090` | `0x84d05da82c78bbe9` | i32 blip, f32 scale | `bool` | Static |
| `SET_BLIP_NAME` | `0x06d179b0` | `0x6d506409f43f5177` | i32 blip, const char *str | `void` | Static |
| `GET_BLIP_FROM_ENTITY` | `0x06d13f70` | `0x4292902f92d3be57` | handle16 ent, i32 flag | `i32 blip` | Static |

### `CAMERA` (5)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `SET_FIRST_PERSON_MODE` | `0x06b189b0` |  | i32 enable (1=FP, 0=TP preserving exact TP zoom) | `void` | Static (precondition, see above) |
| `IS_FIRST_PERSON_MODE_ACTIVE` | `0x06b1d160` |  | none | `bool` | Static (precondition, see above) |
| `FORCE_FIRST_PERSON_CAMERA` | `0x06b1bd30` |  | i32 enable, f32 param | `void` | Static (precondition, see above) |
| `SHAKE_GAMEPLAY_CAM` | `0x06b1a130` | `0xafadfad6264ce4b9` | u32 shakeJoaat, f32 amplitude | `void` | Static |
| `SHAKE_SCRIPT_CAM` | `0x06b1aac0` | `0x3ae90dd31506f196` | u32 shakeJoaat, f32 amplitude | `void` | Static |

### `UI` (7)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `UI_TOAST_POST_TYPE_1` | `0x06d53a10` | `0xe03ed5f3cf89be78` | toast_obj* (ch=1, type=0x4ef5fd08, parent=0xb6f1fdc2; persistent only when duration == -1.0f) | `u32 handle` | Yes |
| `UI_TOAST_POST_TYPE_3` | `0x06d54760` | `0x4d217eb6e757ea26` | toast_obj* (ch=3 help banner) | `u32 handle` | Static |
| `UI_TOAST_CLEAR_CHANNEL` | `0x06d52620` | `0xd462aaf772414bfb` | i32 channel | `void` | Yes |
| `UI_TOAST_DISMISS_HANDLE` | `0x06d52730` |  | i32 channel, u32 handle | `void` | Yes |
| `UI_TOAST_GET_STATE` | `0x06d52820` |  | i32 channel, u32 handle | `i32` | Static |
| `UI_TOAST_POST_TYPE_0` | `0x06d53640` | `0xc3d88b09fdb62e69` | toast_obj* (type 0; layout not documented) | `u32 handle` | Static |
| `UI_TOAST_POST_TYPE_2` | `0x06d54c10` | `0x9e6d7dba958a3325` | toast_obj* (type 2; layout not documented) | `u32 handle` | Static |

### `UIAPP` (1)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `LAUNCH_UIAPP_BY_HASH` | `0x06d5ea60` | `0x60c8b2411c930723` | u32 appHash, ... | `bool` | Static (**unsafe directly**, see above) |

### `UIPROMPT` (10)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `UI_PROMPT_REG_BEGIN` | `0x06c8d920` | `0xa5ae6be6fb06821b` | none | `i32 handle` | Static (precondition, see above) |
| `UI_PROMPT_REG_END` | `0x06c8d430` |  | i32 handle | `void` | Static |
| `UI_PROMPT_SET_CONTROL` | `0x06c8d070` |  | i32 handle, u32 controlHash | `void` | Static |
| `UI_PROMPT_SET_VISIBLE` | `0x06c8bff0` |  | i32 handle, bool visible | `void` | Static |
| `UI_PROMPT_SET_ENABLED` | `0x06c8c100` |  | i32 handle, bool enabled | `void` | Static |
| `UI_PROMPT_IS_VALID` | `0x06c8b9d0` |  | i32 handle | `bool` | Static |
| `UI_PROMPT_IS_VISIBLE` | `0x06c8bb40` |  | i32 handle | `bool` | Static |
| `UI_PROMPT_SET_STANDARD` | `0x06c8e140` |  | i32 handle | `void` | Static |
| `UI_PROMPT_SET_HOLD_MODE` | `0x06c8ddc0` |  | i32 handle, i32 durationMs (>= 500) | `void` | Static |
| `UI_PROMPT_HAS_COMPLETED` | `0x06c8df20` |  | i32 handle | `bool` | Static |

### `DATABINDING` (4)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `DATABIND_READ_INT` | `0x06d5f500` | `0x7da68aeda8f87b28` | u32 handle | `i32` | Static |
| `DATABIND_READ_BOOL` | `0x06d5f5f0` | `0x92832914a11042b4` | u32 handle | `bool` | Static |
| `DATABIND_WRITE_INT` | `0x06d5f690` | `0xc8994726cca3c094` | u32 handle, i32 val | `void` | Static |
| `DATABIND_WRITE_FLOAT` | `0x06d5fa70` | `0x14ea256c20afb413` | u32 handle, f32 val | `void` | Static |

### `AUDIO` (1)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `PLAY_PED_AMBIENT_SPEECH_NATIVE` | `0x06acc610` | `0x9c643b9a8d1b2e3b` | handle16 ped, g6_speech_params_t* (0x50 B) *Name unconfirmed. Disassembly shows a 16-byte handle plus a params pointer, returning i32; no speech arguments could be recovered from direct callers because there are none.* | `i32` | Static |

### `PAD` (1)

| Native | RVA | Native Hash | Args | Return | Live Tested |
|---|---|---|---|---|---|
| `SET_PAD_SHAKE` | `0x06c2f3b0` | `0xeca72f2ab74c7793` | i32 padIdx=0, i32 durationMs, i32 freq (0..256) | `void` | Static |

## Direct C++ Engine Functions (22)

| Function | RVA | Signature | Live Tested |
|---|---|---|---|
| `PlaySoundFrontend_str` | `0x0494a800` | `void(u32 soundHash, const char *soundsetStr, u8 bLoad)` | Yes |
| `audFrontendAudioEntity::PlaySound` | `0x01f12970` | `void(this=0x0cd2ad40, u32 sndHash, u32 setHash, u8 bLoad, u32 0, float -100.0f)` | Yes |
| `CreateObjectRaw` | `0x06c2bf10` | `async promise spawner (init 0x032db790, dtor 0x032dbeb0)` Live-tested via Hub api->create_object_raw in money_spread_lite & gravity_gun on PS5 FW 11.60. | Yes |
| `ScriptMutexLock` | `0x00001050` | `void(mutex* = 0x0e6b6f10)` | Static |
| `PromiseInit` | `0x032db790` | `void(void *outPromise, u64 zero, u64 *userData)` | Static |
| `PromiseDtor` | `0x032dbeb0` | `void(void *promise)` | Static |
| `ScriptPromiseInit` | `0x032db970` | `void(void *outPromise, u64 *promArg0, i32 promArg1); script-callback promise; do not call with 0` | Static |
| `SpawnVehicleDirect` | `0x06ddd370` | `i32(g6_spawn_vehicle_args_t *args, void *cb96, u32 *out_status) — direct engine vehicle spawner (no script promise, auto-streams model, returns reqId or -1)` Live-tested spawning vehicles on PS5 FW 11.60 via vehicle_spawner.g6mod. | Yes |
| `CVehicleFactory` | `0x01d7bff0` | `i32 EnqueueCreateVehicle(CVehicleCreateParams*, cb1, cb2, cb3 by value) — called internally by 0x06ddd370` | Static |
| `IsWeaponWheelOpen` | `0x047ea450` | `bool(void)` | Static |
| `CPedInventory::RemoveClassItems` | `0x03e2c060` | `void(u32 *out, CPedInventory*, u32 classHash, u32 reason)` | Static |
| `CPedInventory::RemoveItem` | `0x040490b0` | `void(i32 *out, inv+0x190, item*, u32 dest=0, u32 reason)` | Static |
| `CUIAppMgr::LaunchQueued` | `0x08c1b000` | `u32(CUIAppMgr*, u32 appHash, LaunchParams*)` | Static |
| `CUIAppMgr::CloseByHash` | `0x04049ca0` | `void(CUIAppMgr*, u32 appHash, bool, bool)` | Static |
| `CUIList::PushBack` | `0x021c6600` | `void(CUIList*, CUIDataItem*)` | Static |
| `CSettingsMenuApp::OnOpen` | `0x051d1d60` | `CSettingsMenuApp::OnOpen` | Static |
| `CSettingsPage::Populate` | `0x052bee60` | `void(CSettingsPage*, u32 pageHash)` | Static |
| `CSettingsGroup::AddToggle` | `0x052c9180` | `void(CSettingsGroup*, u8 def, u32 valHash, u32 idHash, u32 labelHash)` | Static |
| `AddWeaponToInventory` | `0x03914bf0` | `void(u32 *outTxId, void *pedInvPlus190, const g6_add_weapon_params_t *params, g6_empty_weapon_cb_t *cb)` Promise-free pure C++ weapon add called by GIVE_WEAPON_TO_PED (0x06D860F0); 0 scrThread reads across 170 callees. Live-tested on PS5 via gravity_gun.g6mod. | Yes |
| `GetPedInventoryComponent` | `0x01adff60` | `void*(u32 pedId) -> invComp* (+0x18 = CPedInventory*)` | Static |
| `CItemInfoManager::FindItemInfo` | `0x01ad7be0` | `CItemInfo*(u32 itemHash)` | Static |
| `rage::sysMemFree (GPU/Heap)` | `0x003a4ca0` | `void(void *ptr)` | Yes |

## Documented Engine Globals (37)

| Symbol | RVA | Type / Layout |
|---|---|---|
| `g_LocalPlayerPed` | `0x0dcdbcb0` | `CPed*` |
| `g_EntityLifeStateTable` | `0x0b0f6398` | `uint8_t* (5=dying, 6=dead)` |
| `g_PrimaryCPad` | `0x0e063630` | `CPad (+0x490 small motor f32, +0x494 large motor f32, +0x5b0 handle)` |
| `CUIAppMgr` | `0x0e76f518` | `CUIAppMgr* (+0x20 entries { u32 hash, u32 pad, CUIApp *app } stride 0x10 sorted by hash, +0x28 u16 count)` |
| `g_UITypeRegistry` | `0x0e7688c0` | `SwissTable*` |
| `camInterface::ms_RenderingCamera` | `0x0adb8dd0` | `camBaseCamera*` |
| `fwTimer::sm_gameTimeInMilliseconds` | `0x0e799610` | `uint32_t` |
| `fwTimer::sm_gameFrameCount` | `0x0e799614` | `uint32_t` |
| `fwTimer::sm_bCodePaused` | `0x0e799700` | `uint8_t` |
| `fwTimer::sm_bUserPaused` | `0x0e799701` | `uint8_t` |
| `fwTimer::sm_bSystemPaused` | `0x0e7586b2` | `uint8_t` |
| `fwTimer::sm_effectiveTimeScale` | `0x0abab478` | `float` |
| `CClock` | `0x0dcec6d0` | `int32_t[7] {dow, day, month, year, hour, min, sec}` |
| `LAW::sm_WantedScore` | `0x0cb25de0` | `int32_t` |
| `LAW::sm_WantedStars` | `0x0cb25de4` | `int32_t (0..6)` |
| `CWeather::ms_NumWeatherTypes` | `0x0d796a00` | `uint32_t` |
| `CWeather::ms_WeatherTypes` | `0x0d796a38` | `void* (stride 0x38, hash@+0x00)` |
| `fwTimer::sm_scriptTimeScale` | `0x0abab484` | `float (script layer written by SET_TIME_SCALE)` |
| `g_WeaponWheelExtraFlag` | `0x0d827498` | `void* (*(u8*)(ptr + 0x0C) is ORed into IsWeaponWheelOpen)` |
| `g_EquipAttachTable` | `0x09e5e480` | `attach slot -> equip slot index (use 0 or 1 for hands)` |
| `CItemInfo registry` | `0x0d827420` | `void* R (u32 count @ R+0x14, u32 *offsets @ R+0x18)` |
| `CItemInfo presets` | `0x0d827428` | `void* (same layout as the CItemInfo registry)` |
| `CItemInfo pool base` | `0x0e67dac0` | `void* (item = *pool + offsets[i]; u32 hash @ item+0x1C)` |
| `CDuoManager` | `0x0c31f340` | `CDuoMgr** : pointer global, dereference and NULL-check first; then +0x17C meter, +0x180 Jason, +0x184 Lucia, +0x194 level (all int32_t)` |
| `CUIDataModelMgr` | `0x0e76f540` | `CUIDataModelMgr*` |
| `CUIDataBindingMgr` | `0x0c31f988` | `CUIDataBindingMgr*` |
| `CUIEventMgr` | `0x0dcecde0` | `CUIEventMgr*` |
| `CGameSettingsMgr` | `0x0e76f510` | `CGameSettingsMgr*` |
| `CSettingItem pool` | `0x0afac7b0` | `fixed-stride 0x90 pool` |
| `g_ItemDatabase` | `0x0dcedb10` | `CItemDatabase* (+0x58 catalog stride 0x68 [m_ModelHash @ +0x28]; +0x110 UI labels/icons stride 0x30)` |
| `g_ArchetypeMap` | `0x0e561800` | `fwArchetypeManager hash buckets (numBuckets @ +4, stride 0x58)` |
| `g_ArchetypePool` | `0x0e758058` | `fwArchetype** pool array (stride @ 0x0e758060, bitmap @ 0x0e758078)` |
| `g_DrawableStore` | `0x0e792598` | `fwAssetStore<gtaDrawable> (.pdr; pool @ +0x38, stride @ +0x40, bmp @ +0x58)` |
| `g_DwdStore` | `0x0e7924d0` | `fwAssetStore<Dwd> (.pdd; dict array @ obj+0x30)` |
| `g_FragmentStore` | `0x0e799630` | `fwAssetStore<fragType> (.pft; gtaDrawable* @ obj+0x18)` |
| `g_GpuAllocGarlic` | `0x0e7911b0` | `sysMemAllocator* (PS5 unified GPU Garlic heap; vtable[0](this, sz, align))` |
| `g_GpuAllocOnion` | `0x0e7911c0` | `sysMemAllocator* (PS5 unified CPU+GPU Onion heap; vtable[0](this, sz, align))` |

## Documented Struct Offsets (static disassembly)

### `CUIApp` (offsets from `app`)

| Field | Offset | Type | Notes |
|---|---|---|---|
| `UiAppBase` | `app + 0x18` | `sub-object` | returned by CUIApp vtable +0x38 |
| `visibility` | `app + 0x34` | `u32` | UiAppBase+0x1C; weapon wheel (0x2C790E9C) is open when (value & 3) != 1 |
| `suspend` | `app + 0x38` | `u16` | UiAppBase+0x20; 0 = not suspended |
| `state` | `app + 0x3A` | `u8` | UiAppBase+0x22; 2 = running |

## UI App & Settings Page Hashes (`natives.h`, `ui_apps.h`)

| SDK Constant | Value | Notes |
|---|---|---|
| `G6_UIAPP_PAUSE_MENU` | `0x01C46AD2` |  |
| `G6_UIAPP_MAP` | `0x8646B488` |  |
| `G6_UIAPP_HUD_QUICK_SELECT` | `0x2C790E9C` |  |
| `G6_UIAPP_SETTINGS_MENU` | `0x72417E17` |  |
| `G6_UIAPP_SHOP_MENU` | `0x4CE02008` |  |
| `G6_UIAPP_CELLPHONE` | `0xC44A10D7` |  |
| `G6_UIAPP_CELLPHONE_CAMERA` | `0x85F484DE` |  |
| `G6_SETTINGS_PAGE_GENERAL` | `0x16C6CA54` | unused in v01.002.001 |
| `G6_SETTINGS_PAGE_GAMEPLAY` | `0xBD09C566` | tab 2: plain list, always present |
| `G6_SETTINGS_PAGE_GRAPHICS` | `0x7A62CA2D` | unused in v01.002.001 |
| `G6_SETTINGS_PAGE_DISPLAY` | `0x8CB118F1` | tab 3 |
| `G6_SETTINGS_PAGE_AUDIO` | `0xB86613FF` | tab 6 |
| `G6_SETTINGS_PAGE_CAMERA` | `0xB2A81841` | tab 5 |
| `G6_SETTINGS_PAGE_CONTROLS` | `0x1B243ADF` | tab 0 |
| `G6_SETTINGS_PAGE_INPUTS` | `0x85556C49` | tab 1 |
| `G6_SETTINGS_PAGE_UI` | `0xE1FAE40B` | tab 4 |
| `G6_SETTINGS_PAGE_ACCOUNT` | `0x5926D505` | tab 7 (conditional) |

## SDK Header Helpers

All are included by `<gta6/sdk.h>`.

### `natives.h`: Native wrappers

```c
gta6_handle_t g6_player_ped_id(const gta6_api_t *api);
g6_vec4_t g6_get_entity_coords(const gta6_api_t *api, gta6_handle_t ent, int32_t alive);
void g6_set_entity_coords(const gta6_api_t *api, gta6_handle_t ent, float x, float y, float z);
int g6_get_ground_z(const gta6_api_t *api, float x, float y, float z, float *out_z);
int32_t g6_get_entity_health(const gta6_api_t *api, gta6_handle_t ent);
int32_t g6_get_entity_max_health(const gta6_api_t *api, gta6_handle_t ent);
void g6_set_entity_health(const gta6_api_t *api, gta6_handle_t ent, int32_t health);
void g6_set_wanted_level(const gta6_api_t *api, int32_t stars);
int32_t g6_get_wanted_level(const gta6_api_t *api);
gta6_handle_t g6_get_vehicle_ped_is_in(const gta6_api_t *api, gta6_handle_t ped, int32_t include_last);
gta6_handle_t g6_get_vehicle_ped_is_using(const gta6_api_t *api, gta6_handle_t ped);
gta6_handle_t g6_get_vehicle_ped_is_entering(const gta6_api_t *api, gta6_handle_t ped);
float g6_get_entity_height_above_ground(const gta6_api_t *api, gta6_handle_t ent);
void g6_set_vehicle_forward_speed(const gta6_api_t *api, gta6_handle_t veh, float speed);
void g6_fix_vehicle_deformation(const gta6_api_t *api, gta6_handle_t veh);
int g6_is_waypoint_active(const gta6_api_t *api);
g6_vec4_t g6_get_waypoint_coords(const gta6_api_t *api);
void g6_set_entity_heading(const gta6_api_t *api, gta6_handle_t ent, float heading_rad);
void g6_set_entity_velocity(const gta6_api_t *api, gta6_handle_t ent, float vx, float vy, float vz);
void g6_apply_force_to_entity(const gta6_api_t *api, gta6_handle_t ent, int32_t force_type, float fx, float fy, float fz, float ox, float oy, float oz, int32_t bone, int is_dir_rel, int ignore_up, int is_mass_indep, int is_high_detail, int scale_by_time);
int g6_is_entity_a_ped(const gta6_api_t *api, gta6_handle_t ent);
int g6_is_entity_a_vehicle(const gta6_api_t *api, gta6_handle_t ent);
void g6_set_new_waypoint(const gta6_api_t *api, float x, float y, float z);
void g6_clear_waypoint(const gta6_api_t *api);
void g6_set_time_scale(const gta6_api_t *api, float scale);
void g6_set_clock_time(const gta6_api_t *api, int32_t hour, int32_t minute, int32_t second);
int32_t g6_get_clock_hours(const gta6_api_t *api);
int g6_is_first_person(const gta6_api_t *api);
void g6_set_first_person(const gta6_api_t *api, int enable);
void g6_set_pad_shake(const gta6_api_t *api, int32_t duration_ms, int32_t freq);
void g6_set_pad_rumble(const gta6_api_t *api, float small_motor, float large_motor);
int32_t g6_create_vehicle_raw(const gta6_api_t *api, uint64_t model_hash, float x, float y, float z, float heading_rad, uint32_t *out_status);
uint64_t g6_create_vehicle(const gta6_api_t *api, uint64_t model_hash, float x, float y, float z, float heading_rad);
void g6_set_vehicle_engine_on(const gta6_api_t *api, gta6_handle_t veh, int on, int instant, int disable_autostart);
float g6_get_entity_heading(const gta6_api_t *api, gta6_handle_t ent);
g6_vec4_t g6_get_entity_forward_vec(const gta6_api_t *api, gta6_handle_t ent);
void g6_set_infinite_ammo_clip(const gta6_api_t *api, gta6_handle_t ped, int enable);
void g6_set_infinite_ammo(const gta6_api_t *api, gta6_handle_t ped, int enable);
uint32_t g6_get_weather_count(const gta6_api_t *api);
uint32_t g6_get_weather_hash_at(const gta6_api_t *api, uint32_t idx);
void g6_set_weather_type(const gta6_api_t *api, uint32_t weather_hash, int transition, float transition_sec);
gta6_handle_t g6_get_focused_target(const gta6_api_t *api);
void g6_clear_ped_tasks(const gta6_api_t *api, gta6_handle_t ped);
void g6_task_hands_up(const gta6_api_t *api, gta6_handle_t ped, int32_t dur_ms, gta6_handle_t face_ped);
void g6_task_turn_to_face(const gta6_api_t *api, gta6_handle_t ped, gta6_handle_t target, int32_t dur_ms);
void g6_task_look_at_entity(const gta6_api_t *api, gta6_handle_t ped, gta6_handle_t target, int32_t dur_ms);
void g6_task_smart_flee_coord(const gta6_api_t *api, gta6_handle_t ped, float x, float y, float z, float safe_dist, int32_t dur_ms);
void g6_task_combat_ped(const gta6_api_t *api, gta6_handle_t ped, gta6_handle_t target);
int32_t g6_create_ped_raw(const gta6_api_t *api, uint64_t model_hash, float x, float y, float z, float heading_rad, uint32_t *out_status);
uint64_t g6_create_ped(const gta6_api_t *api, uint64_t model_hash, float x, float y, float z, float heading_rad);
void g6_request_model(const gta6_api_t *api, uint64_t model_hash);
int g6_has_model_loaded(const gta6_api_t *api, uint64_t model_hash);
void g6_set_model_as_no_longer_needed(const gta6_api_t *api, uint64_t model_hash);
int g6_is_model_valid(const gta6_api_t *api, uint64_t model_hash);
int g6_is_model_a_vehicle(const gta6_api_t *api, uint64_t model_hash);
int g6_is_model_a_ped(const gta6_api_t *api, uint64_t model_hash);
void g6_request_anim_dict(const gta6_api_t *api, uint32_t dict_joaat);
int g6_has_anim_dict_loaded(const gta6_api_t *api, uint32_t dict_joaat);
void g6_remove_anim_dict(const gta6_api_t *api, uint32_t dict_joaat);
int g6_does_anim_dict_exist(const gta6_api_t *api, uint32_t dict_joaat);
void g6_request_clip_set(const gta6_api_t *api, uint32_t clipset_hash);
int g6_has_clip_set_loaded(const gta6_api_t *api, uint32_t clipset_hash);
void g6_remove_clip_set(const gta6_api_t *api, uint32_t clipset_hash);
void g6_task_scripted_anim(const gta6_api_t *api, gta6_handle_t ped, const g6_scripted_anim_params_t *params);
void g6_stop_anim_task(const gta6_api_t *api, gta6_handle_t ped, uint32_t dict_joaat, uint32_t clip_joaat, float blend_out_sec);
int g6_is_entity_playing_anim(const gta6_api_t *api, gta6_handle_t ent, uint32_t dict_joaat, uint32_t clip_joaat);
float g6_get_entity_anim_time(const gta6_api_t *api, gta6_handle_t ent, uint32_t dict_joaat, uint32_t clip_joaat);
int g6_does_entity_exist(const gta6_api_t *api, gta6_handle_t ent);
int g6_is_entity_dead(const gta6_api_t *api, gta6_handle_t ent);
uint64_t g6_get_entity_model(const gta6_api_t *api, gta6_handle_t ent);
void g6_set_entity_coords_no_offset(const gta6_api_t *api, gta6_handle_t ent, float x, float y, float z);
g6_vec4_t g6_get_offset_from_entity_in_world_coords(const gta6_api_t *api, gta6_handle_t ent, float ox, float oy, float oz);
void g6_freeze_entity_position(const gta6_api_t *api, gta6_handle_t ent, int freeze);
void g6_set_entity_invincible(const gta6_api_t *api, gta6_handle_t ent, int invincible);
void g6_set_entity_can_be_damaged(const gta6_api_t *api, gta6_handle_t ent, int can_be_damaged);
int g6_get_entity_can_be_damaged(const gta6_api_t *api, gta6_handle_t ent);
void g6_set_entity_visible(const gta6_api_t *api, gta6_handle_t ent, int visible);
int g6_is_entity_visible(const gta6_api_t *api, gta6_handle_t ent);
void g6_set_entity_collision(const gta6_api_t *api, gta6_handle_t ent, int collision, int keep_phys);
void g6_set_entity_alpha(const gta6_api_t *api, gta6_handle_t ent, int32_t alpha, int skin);
int32_t g6_get_entity_alpha(const gta6_api_t *api, gta6_handle_t ent);
void g6_reset_entity_alpha(const gta6_api_t *api, gta6_handle_t ent);
int g6_is_entity_attached(const gta6_api_t *api, gta6_handle_t ent);
void g6_detach_entity(const gta6_api_t *api, gta6_handle_t ent, int dynamic, int collision);
void g6_delete_ped(const gta6_api_t *api, gta6_handle_t *ped_ptr);
void g6_delete_vehicle(const gta6_api_t *api, gta6_handle_t *veh_ptr);
void g6_delete_object(const gta6_api_t *api, gta6_handle_t *obj_ptr);
void g6_set_entity_as_no_longer_needed(const gta6_api_t *api, gta6_handle_t *ent_ptr);
void g6_clear_ped_tasks_immediately(const gta6_api_t *api, gta6_handle_t ped);
void g6_task_enter_vehicle(const gta6_api_t *api, gta6_handle_t ped, gta6_handle_t veh, int32_t timeout_ms, int32_t seat_idx, float speed, int32_t flags);
void g6_task_warp_ped_into_vehicle(const gta6_api_t *api, gta6_handle_t ped, gta6_handle_t veh, int32_t seat_idx);
void g6_task_leave_any_vehicle(const gta6_api_t *api, gta6_handle_t ped, int32_t delay_ms, int32_t flags);
void g6_task_wander_standard(const gta6_api_t *api, gta6_handle_t ped);
void g6_task_wander_in_area(const gta6_api_t *api, gta6_handle_t ped, float x, float y, float z, float radius, float min_wait, float max_wait, int32_t flags);
void g6_task_follow_nav_mesh_to_coord(const gta6_api_t *api, gta6_handle_t ped, float x, float y, float z, int32_t nav_flags);
void g6_task_go_to_coord_any_means(const gta6_api_t *api, gta6_handle_t ped, float x, float y, float z, float speed, gta6_handle_t optional_veh, int32_t drive_flags, float stop_range);
int32_t g6_blip_add_for_coords(const gta6_api_t *api, uint32_t style_hash, float x, float y, float z);
int32_t g6_blip_add_for_entity(const gta6_api_t *api, uint32_t style_hash, gta6_handle_t ent);
int32_t g6_blip_add_for_radius(const gta6_api_t *api, uint32_t style_hash, float x, float y, float z, float radius);
void g6_remove_blip(const gta6_api_t *api, int32_t *blip_ptr);
int g6_does_blip_exist(const gta6_api_t *api, int32_t blip);
g6_vec4_t g6_get_blip_coords(const gta6_api_t *api, int32_t blip);
int g6_set_blip_coords(const gta6_api_t *api, int32_t blip, float x, float y, float z);
void g6_set_blip_sprite(const gta6_api_t *api, int32_t blip, uint32_t sprite_hash, int flag);
int g6_blip_add_modifier(const gta6_api_t *api, int32_t blip, uint32_t mod_hash);
int g6_blip_remove_modifier(const gta6_api_t *api, int32_t blip, uint32_t mod_hash);
int g6_set_blip_scale(const gta6_api_t *api, int32_t blip, float scale);
void g6_set_blip_name(const gta6_api_t *api, int32_t blip, const char *label);
int32_t g6_get_blip_from_entity(const gta6_api_t *api, gta6_handle_t ent, int32_t flag);
```

### `weapons.h`: Weapons, inventory & Weapon Wheel renaming

```c
uint32_t g6_text_set_custom(const gta6_api_t *api, uint32_t idx, const char *str);
uint64_t g6_find_item_info(const gta6_api_t *api, uint32_t weapon_hash);
uint64_t g6_find_itemdb_table(const gta6_api_t *api, uint32_t weapon_hash, uint32_t arr_off, uint32_t cnt_off, uint32_t stride);
uint64_t g6_find_itemdb_catalog(const gta6_api_t *api, uint32_t weapon_hash);
uint64_t g6_find_itemdb_ui(const gta6_api_t *api, uint32_t weapon_hash);
int g6_weapon_set_model(const gta6_api_t *api, uint32_t weapon_hash, uint64_t model_hash, uint64_t *out_orig_db_mdl);
int g6_weapon_set_base_damage(const gta6_api_t *api, uint32_t weapon_hash, float new_dmg, float *out_orig_dmg);
void g6_weapon_restore_wheel(g6_wpn_label_backup_t *bk);
int g6_weapon_rename_wheel_ex(const gta6_api_t *api, uint32_t weapon_hash, uint32_t name_hash, uint32_t desc_hash, uint32_t brand_hash, uint32_t flags, g6_wpn_label_backup_t *bk);
int g6_weapon_rename_wheel(const gta6_api_t *api, uint32_t weapon_hash, uint32_t name_hash, uint32_t desc_hash, uint32_t brand_hash, g6_wpn_label_backup_t *bk);
int g6_give_weapon_direct_ex(const gta6_api_t *api, uint64_t ped_ptr, uint32_t weapon_hash, int32_t ammo_count, int equip_now, int skip_slot_check, uint32_t slot_full_policy, int *out_stage);
int g6_give_weapon_direct(const gta6_api_t *api, uint64_t ped_ptr, uint32_t weapon_hash, int32_t ammo_count, int equip_now, int skip_slot_check);
int64_t g6_get_inventory_id(const gta6_api_t *api, gta6_handle_t ped);
void g6_remove_all_ped_ammo(const gta6_api_t *api, gta6_handle_t ped);
void g6_set_ped_ammo_by_type(const gta6_api_t *api, gta6_handle_t ped, uint32_t ammo_hash, int32_t amount);
uint32_t g6_get_selected_ped_weapon(const gta6_api_t *api, gta6_handle_t ped);
int g6_has_ped_got_weapon(const gta6_api_t *api, gta6_handle_t ped, uint32_t weapon_hash);
int g6_item_slot_tags(const gta6_api_t *api, uint32_t weapon_hash);
uint64_t g6_where_is_weapon(const gta6_api_t *api, uint64_t ped_ptr, uint32_t weapon_hash);
int g6_set_current_ped_weapon_ex(const gta6_api_t *api, gta6_handle_t ped, uint32_t weapon_hash, int equip_now, int32_t attach_slot, int instant, int force_skip_chk, int defer);
int g6_set_current_ped_weapon(const gta6_api_t *api, gta6_handle_t ped, uint32_t weapon_hash, int equip_now);
gta6_handle_t g6_get_current_weapon_entity(const gta6_api_t *api, gta6_handle_t ped, int32_t attach_slot);
```

### `protagonists.h`: Jason, Lucia & duo manager

```c
uint64_t g6_get_local_ped_model(const gta6_api_t *api);
int g6_is_playing_jason(const gta6_api_t *api);
int g6_is_playing_lucia(const gta6_api_t *api);
uint64_t g6_get_duo_mgr(const gta6_api_t *api);
uint32_t g6_get_character_hash(const gta6_api_t *api, gta6_handle_t ped);
gta6_handle_t g6_get_other_protagonist_ped(const gta6_api_t *api);
int32_t g6_duo_read_i32(const gta6_api_t *api, uint32_t off);
int32_t g6_get_duo_meter(const gta6_api_t *api);
int32_t g6_get_duo_level(const gta6_api_t *api);
int g6_is_ped_in_group(const gta6_api_t *api, gta6_handle_t ped);
int g6_are_peds_in_same_group(const gta6_api_t *api, gta6_handle_t a, gta6_handle_t b);
```

### `ui_apps.h`: CUIAppMgr queries & UIPROMPT

```c
uint64_t g6_find_ui_app(const gta6_api_t *api, uint32_t app_hash);
uint64_t g6_get_ui_app_base(uint64_t app);
int g6_is_ui_app_active(const gta6_api_t *api, uint32_t app_hash);
int g6_is_weapon_wheel_open(const gta6_api_t *api);
int32_t g6_prompt_begin(const gta6_api_t *api);
void g6_prompt_end(const gta6_api_t *api, int32_t handle);
void g6_prompt_set_control(const gta6_api_t *api, int32_t handle, uint32_t control_hash);
void g6_prompt_set_visible(const gta6_api_t *api, int32_t handle, int visible);
void g6_prompt_set_enabled(const gta6_api_t *api, int32_t handle, int enabled);
void g6_prompt_set_standard(const gta6_api_t *api, int32_t handle);
void g6_prompt_set_hold(const gta6_api_t *api, int32_t handle, int32_t dur_ms);
int g6_prompt_has_completed(const gta6_api_t *api, int32_t handle);
```

### `pools.h`: RAGE 9 entity pools, packed coords, GUID handles & script globals

```c
int g6_pool_ptr_valid(uint64_t p);
uint64_t g6_handle_to_entity(const gta6_api_t *api, const gta6_handle_t *h);
int g6_entity_to_handle(const gta6_api_t *api, uint64_t entity_ptr, gta6_handle_t *out, int create_if_absent);
uint8_t g6_entity_type(uint64_t entity_ptr);
uint32_t g6_entity_pool_id(uint64_t entity_ptr);
g6_vec4_t g6_unpack_world_pos(uint64_t packed16_addr);
g6_vec4_t g6_entity_get_pos_fast(uint64_t entity_ptr);
int g6_cam_get_basis(const gta6_api_t *api, g6_vec4_t *out_pos, g6_vec4_t *out_fwd, g6_vec4_t *out_right, g6_vec4_t *out_up);
uint32_t g6_pool_get_all_ptrs(const gta6_api_t *api, uint32_t pool_global_rva, uint8_t expect_type, uint64_t *out_ptrs, uint32_t max_out);
uint32_t g6_pool_used_count(const gta6_api_t *api, uint32_t pool_global_rva);
uint32_t g6_pool_for_each(const gta6_api_t *api, uint32_t pool_global_rva, uint8_t expect_type, g6_pool_iter_fn_t cb, void *user);
uint32_t g6_world_for_each_vehicle(const gta6_api_t *api, g6_pool_iter_fn_t cb, void *user);
uint32_t g6_world_for_each_ped(const gta6_api_t *api, g6_pool_iter_fn_t cb, void *user);
uint32_t g6_world_for_each_object(const gta6_api_t *api, g6_pool_iter_fn_t cb, void *user);
uint32_t g6_world_get_all_vehicle_ptrs(const gta6_api_t *api, uint64_t *out, uint32_t cap);
uint32_t g6_world_get_all_ped_ptrs(const gta6_api_t *api, uint64_t *out, uint32_t cap);
uint32_t g6_world_get_all_object_ptrs(const gta6_api_t *api, uint64_t *out, uint32_t cap);
uint32_t g6_pool_get_all_handles(const gta6_api_t *api, uint32_t pool_global_rva, uint8_t expect_type, gta6_handle_t *out, uint32_t cap, int create_guid);
uint32_t g6_world_get_all_vehicles(const gta6_api_t *api, gta6_handle_t *out, uint32_t cap, int create_guid);
uint32_t g6_world_get_all_peds(const gta6_api_t *api, gta6_handle_t *out, uint32_t cap, int create_guid);
uint32_t g6_world_get_all_objects(const gta6_api_t *api, gta6_handle_t *out, uint32_t cap, int create_guid);
void *g6_get_script_global_ptr(const gta6_api_t *api, uint32_t program_id, uint32_t byte_offset, uint32_t access_size);
```

### `draw2d.h`: 2D quads, sprites, crosshairs, bars & micro-font HUD

```c
uint64_t g6_draw_f2u64(float f);
uint64_t g6_draw_clamp_u8(int v);
void g6_draw_rect_rot(const gta6_api_t *api, float x, float y, float w, float h, float rot_rad, int r, int g, int b, int a);
void g6_draw_rect(const gta6_api_t *api, float x, float y, float w, float h, int r, int g, int b, int a);
void g6_draw_sprite_uv(const gta6_api_t *api, uint64_t dict_hash, uint64_t tex_hash, float x, float y, float w, float h, float rot_deg, int r, int g, int b, int a, float u0, float v0, float u1, float v1);
void g6_draw_sprite(const gta6_api_t *api, uint64_t dict_hash, uint64_t tex_hash, float x, float y, float w, float h, float rot_deg, int r, int g, int b, int a);
void g6_draw_set_order(const gta6_api_t *api, int32_t selector);
int g6_has_txd_loaded(const gta6_api_t *api, uint64_t dict_hash);
uint32_t g6_draw_write_buf(const gta6_api_t *api);
int g6_draw_guard_begin(const gta6_api_t *api, g6_draw_guard_t *guard, uint32_t game_frame);
void g6_draw_bar(const gta6_api_t *api, float x, float y, float w, float h, float frac, int r, int g, int b, int a);
void g6_draw_crosshair(const gta6_api_t *api, float arm_len, float gap, float thick, int r, int g, int b, int a);
void g6_draw_7seg_digit(const gta6_api_t *api, uint32_t digit, float cx, float cy, float w, float h, float t, int r, int g, int b, int a);
void g6_draw_7seg_uint(const gta6_api_t *api, uint32_t value, float right_x, float cy, float digit_w, float digit_h, float thick, int r, int g, int b, int a);
uint16_t g6_draw_micro_mask(char ch);
uint32_t g6_draw_micro_count_runs(uint16_t mask, int *use_vert);
uint32_t g6_draw_micro_glyph(const gta6_api_t *api, char ch, float x0, float y0, float cw, float ch_h, int r, int g, int b, int a, uint32_t budget);
uint32_t g6_draw_text_micro_ex(const gta6_api_t *api, const char *text, float x, float y, float char_h, int r, int g, int b, int a, uint32_t max_quads);
uint32_t g6_draw_text_micro(const gta6_api_t *api, const char *text, float x, float y, float char_h, int r, int g, int b, int a);
uint32_t g6_tx_rgba(int r, int g, int b, int a);
void g6_tx_quad(const gta6_api_t *api, float cx, float cy, float w, float h, float rot_rad, uint32_t rgba);
float g6_tx_run(const gta6_api_t *api, const char *s, float x_norm, float y_top, float cap_h, uint32_t rgba, uint32_t *budget);
float g6_text_vec_width(const char *s, float cap_h);
uint32_t g6_draw_text_vec(const gta6_api_t *api, const char *s, float x, float y_top, float cap_h, uint32_t rgba, uint32_t flags, uint32_t *budget);
uint32_t g6_draw_banner_micro_ex(const gta6_api_t *api, const char *text, float cx, float cy, float char_h, int tr, int tg, int tb, int ta, int plate_a);
uint32_t g6_draw_banner_micro(const gta6_api_t *api, const char *text, float cx, float cy, float char_h, int tr, int tg, int tb, int ta);
```

### `fiber.h`: Stackful cooperative Script Fibers

```c
int g6_fiber_start(g6_fiber_t *fb, uint8_t *stack_mem, uint32_t stack_bytes, g6_fiber_fn_t fn, void *user);
void g6_fiber_cancel(g6_fiber_t *fb);
int g6_fiber_is_active(const g6_fiber_t *fb);
void g6_fiber_wait_ms(g6_fiber_t *fb, uint32_t ms);
int g6_fiber_tick(g6_fiber_t *fb, const gta6_api_t *api, const gta6_frame_t *fr);
```

### `handling.h`: CHandlingDataMgr, FPS globals & Tier-1 fiDeviceRelative mount

```c
int g6_h_ptr_ok(uint64_t p);
uint32_t g6_h_fmix32(uint32_t h);
uint64_t g6_handling_swiss_find(uint64_t map_obj, uint32_t key_hash, uint32_t ptr_off, uint32_t cap_off, uint32_t grp_off);
uint64_t g6_vehicle_get_handling_map(const gta6_api_t *api, uint64_t veh_ptr);
uint64_t g6_vehicle_get_handling_comp(const gta6_api_t *api, uint64_t veh_ptr, uint32_t comp_hash);
uint64_t g6_vehicle_get_core_handling(const gta6_api_t *api, uint64_t veh_ptr);
uint64_t g6_vehicle_get_handling_container(const gta6_api_t *api, uint64_t veh_ptr);
uint64_t g6_handling_container_find_comp(uint64_t container, uint32_t comp_hash);
uint32_t g6_video_get_frame_period_us(const gta6_api_t *api);
g6_video_fps_state_t g6_video_save_fps_state(const gta6_api_t *api);
int g6_video_flip_interval_valid(uint8_t flip_interval);
int g6_video_set_fps_hint(const gta6_api_t *api, uint32_t target_hz, uint8_t flip_interval);
void g6_video_restore_fps_state(const gta6_api_t *api, g6_video_fps_state_t saved);
void *g6_fidev_mount_override_alloc(const gta6_api_t *api, const char *prefix, const char *sandbox_dir, uint8_t read_only);
```

### `mesh_swap.h`: Runtime PS5 RAGE 9 custom 3D mesh (.g6mesh) GPU swapper

```c
void *g6_gpu_alloc(const gta6_api_t *api, size_t bytes);
void g6_gpu_free(const gta6_api_t *api, void *ptr);
uint32_t g6_get_streaming_index(const gta6_api_t *api, uint64_t arch);
void g6_streaming_set_ref(const gta6_api_t *api, uint32_t *handle_slot, uint32_t str_idx, uint32_t flags);
uint64_t g6_find_archetype(const gta6_api_t *api, uint64_t model_hash);
uint64_t g6_resolve_drawable(const gta6_api_t *api, uint64_t arch);
int g6_mesh_f32_finite(float f);
int g6_mesh_validate_hdr(const g6_mesh_hdr_t *hdr);
uint64_t g6_vsharp_alloc(const gta6_api_t *api);
void g6_cpu_flush_range(const void *p, size_t len);
void g6_write_vsharp_raw(uint64_t vsharp_ptr, uint32_t w0, uint32_t w1, uint32_t w2, uint32_t w3);
void g6_write_vsharp_preserve(uint64_t vsharp_ptr, uint64_t buf_addr, uint32_t byte_len, uint32_t orig_w1, uint32_t orig_w3);
void g6_write_vsharp(uint64_t vsharp_ptr, uint64_t buf_addr, uint32_t byte_len);
int g6_mesh_buf_elem_count(uint64_t buf_ptr, uint32_t byte_len, uint32_t *out_cnt);
void g6_mesh_restore(const gta6_api_t *api, g6_mesh_backup_t *bk);
void g6_mesh_restore_and_take_bufs(const gta6_api_t *api, g6_mesh_backup_t *bk, void **out_vb, void **out_mslt);
int g6_mesh_donor_shares_objects(const gta6_api_t *api, uint64_t models_ptr, uint16_t model_cnt, uint64_t geom, uint64_t vb, uint64_t fvf, uint64_t mslt, uint64_t mbuf);
int g6_mesh_apply_buffers(const gta6_api_t *api, const g6_mesh_hdr_t *hdr, void *vb_gpu, void *mslt_gpu, g6_mesh_backup_t *bk, void **out_old_vb, void **out_old_mslt);
```

### `sim.h`: Pause-safe timers, RNG & distance

```c
uint32_t g6_deadline(const gta6_frame_t *fr, uint32_t ms);
int g6_expired(const gta6_frame_t *fr, uint32_t deadline_ms);
void g6_rng_seed(g6_rng_t *r, uint32_t seed);
uint32_t g6_rng_u32(g6_rng_t *r);
uint32_t g6_rng_range(g6_rng_t *r, uint32_t n);
float g6_dist2_2d(float ax, float ay, float bx, float by);
float g6_dist2_3d(float ax, float ay, float az, float bx, float by, float bz);
```

## Weather Hashes (15 of 168 CWeather table entries; SET_WEATHER_TYPE is static-only)

> GTA VI uses RAGE 9 / RDR2-derived weather names (SUNNY, FOG, HURRICANE, HIGHPRESSURE, OVERCASTDARK) rather than GTA V names (EXTRASUNNY, FOGGY). These 15 hashes were found in the live CWeather table; that shows table membership only. SET_WEATHER_TYPE (0x06BC52E0) itself is static-only: no weather change has been confirmed on a PS5. The raw dump is not in the repository, and 11 of the 15 hashes do not occur in eboot.bin.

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
