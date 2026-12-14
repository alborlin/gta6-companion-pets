--!strict
-- Thin verified-native wrappers for Companion Pets (GTA VI 1.0.2.1 / VISE ABI 1.1).
-- Signatures taken from VISE docs/re-shards, scripts/lib/npc_director.luau patterns,
-- and docs/luau-cookbook.md. Guessed or unverified call shapes are marked TODO.

local Native = {}

local ZERO_HANDLE = string.rep("\0", 16)

function Native.available(): boolean
	return type(vise) == "table"
		and type(vise.native) == "table"
		and vise.native.available() == true
end

function Native.has(name: string): boolean
	if not Native.available() then
		return false
	end
	return vise.native.resolve(name) ~= nil
end

function Native.valid_handle(h: string?): boolean
	return type(h) == "string" and #h == 16 and h ~= ZERO_HANDLE and vise.native.handle_valid(h)
end

function Native.player_ped(): string?
	if not Native.available() then
		return nil
	end
	local ok, ped = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
	if ok and Native.valid_handle(ped) then
		return ped
	end
	return nil
end

function Native.player_index(): number
	if not Native.available() then
		return 0
	end
	local ok, idx = pcall(vise.native.call, "PLAYER::GET_PLAYER_INDEX", "->i32")
	if ok and type(idx) == "number" then
		return idx
	end
	return 0
end

function Native.entity_exists(entity: string): boolean
	if not Native.valid_handle(entity) then
		return false
	end
	local ok, exists = pcall(vise.native.call, "ENTITY::DOES_ENTITY_EXIST", "h->b", entity)
	return ok and exists == true
end

function Native.entity_coords(entity: string): (boolean, number, number, number)
	local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", entity, true)
	if not ok then
		return false, 0.0, 0.0, 0.0
	end
	return true, x, y, z
end

function Native.entity_heading(entity: string): (boolean, number)
	local ok, heading = pcall(vise.native.call, "ENTITY::GET_ENTITY_HEADING", "h->f32", entity)
	if not ok then
		return false, 0.0
	end
	return true, heading
end

function Native.entity_model(entity: string): string?
	local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", entity)
	if not ok then
		return nil
	end
	if type(model) == "string" then
		return string.upper(model)
	end
	return nil
end

function Native.is_ped(entity: string): boolean
	if not Native.entity_exists(entity) then
		return false
	end
	-- Prefer explicit ped check when present.
	if Native.has("ENTITY::IS_ENTITY_A_PED") then
		local ok, yes = pcall(vise.native.call, "ENTITY::IS_ENTITY_A_PED", "h->b", entity)
		return ok and yes == true
	end
	return true
end

function Native.current_vehicle(ped: string): string?
	local ok_v, veh = pcall(vise.native.call, "PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false)
	if not ok_v or not Native.valid_handle(veh) then
		return nil
	end
	if not Native.entity_exists(veh) then
		return nil
	end
	return veh
end

function Native.is_in_any_vehicle(ped: string): boolean
	local ok, inside = pcall(vise.native.call, "PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", ped, false)
	return ok and inside == true
end

function Native.set_mission_entity(entity: string, mission: boolean, keep: boolean)
	pcall(vise.native.call, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", entity, mission, keep)
end

function Native.set_invincible(entity: string, on: boolean)
	pcall(vise.native.call, "ENTITY::SET_ENTITY_INVINCIBLE", "h,b->", entity, on)
end

function Native.set_visible(entity: string, on: boolean)
	pcall(vise.native.call, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", entity, on)
end

function Native.delete_entity(entity: string)
	-- Cookbook uses buf delete in some samples; handle form is used widely in examples.
	pcall(vise.native.call, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", entity, true, true)
	pcall(vise.native.call, "ENTITY::DELETE_ENTITY", "h->", entity)
end

function Native.clear_tasks(ped: string, immediate: boolean?)
	if immediate == true then
		pcall(vise.native.call, "TASK::CLEAR_PED_TASKS_IMMEDIATELY", "h->", ped)
	else
		pcall(vise.native.call, "TASK::CLEAR_PED_TASKS", "h->", ped)
	end
end

function Native.set_blocking_events(ped: string, block: boolean)
	pcall(vise.native.call, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, block)
end

function Native.set_relationship_group(ped: string, group_hash: number)
	pcall(vise.native.call, "PED::SET_PED_RELATIONSHIP_GROUP_HASH", "h,u32->", ped, group_hash)
end

function Native.set_relationship_between_groups(rel: number, a: number, b: number)
	pcall(vise.native.call, "PED::SET_RELATIONSHIP_BETWEEN_GROUPS", "i32,u32,u32->", rel, a, b)
end

-- Verified COMPANION / PLAYER group hashes from VISE vise_helpers.luau (binary-proven JOAAT32).
Native.REL = {
	COMPANION = 0x880E50D5,
	PLAYER = 0x6F0783F5,
	LIKE = 2,
	RESPECT = 1,
	HATE = 5,
}

function Native.setup_pet_relationship(pet: string)
	Native.set_relationship_group(pet, Native.REL.COMPANION)
	Native.set_relationship_between_groups(Native.REL.LIKE, Native.REL.COMPANION, Native.REL.PLAYER)
	Native.set_relationship_between_groups(Native.REL.LIKE, Native.REL.PLAYER, Native.REL.COMPANION)
end

-- Follow offset. Signature from re-shards: h,h,v3,f32,i32,f32,b,b,b,b,b->
-- Unused trailing bools still require padding cells.
function Native.task_follow(pet: string, target: string, speed: number?)
	local spd = if speed ~= nil then speed else 2.0
	pcall(
		vise.native.call,
		"TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY",
		"h,h,v3,f32,i32,f32,b,b,b,b,b->",
		pet,
		target,
		0.0,
		-1.5,
		0.0,
		spd,
		-1,
		2.0,
		true,
		false,
		false,
		false,
		true
	)
end

-- Come to player. Signature: h,h,i32,f32,f32->
function Native.task_go_to_entity(pet: string, target: string, speed: number?)
	local spd = if speed ~= nil then speed else 3.0
	pcall(vise.native.call, "TASK::TASK_GO_TO_ENTITY", "h,h,i32,f32,f32->", pet, target, -1, 1.5, spd)
end

-- Stay. Signature: h,i32->
function Native.task_stand_still(pet: string)
	pcall(vise.native.call, "TASK::TASK_STAND_STILL", "h,i32->", pet, -1)
end

-- Combat. Signature from npc_director: h,h,u32,i32,i32,i32->
function Native.task_combat_ped(pet: string, target: string, flags: number?)
	local f = if flags ~= nil then flags else 0
	pcall(vise.native.call, "TASK::TASK_COMBAT_PED", "h,h,u32,i32,i32,i32->", pet, target, f, 16, 0, 0)
end

-- Animal charge. Stub skips trailing args: h,h,_,_->
function Native.task_animal_charge(pet: string, target: string)
	if Native.has("TASK::TASK_COMBAT_ANIMAL_CHARGE_PED") then
		pcall(vise.native.call, "TASK::TASK_COMBAT_ANIMAL_CHARGE_PED", "h,h,i32,b->", pet, target, 0, false)
	else
		Native.task_combat_ped(pet, target, 0)
	end
end

-- Scare/flee for cats when a soft response is preferred.
function Native.task_flee_ped(pet: string, threat: string)
	if Native.has("TASK::TASK_FLEE_PED") then
		pcall(
			vise.native.call,
			"TASK::TASK_FLEE_PED",
			"h,h,i32,u64->",
			pet,
			threat,
			0,
			"0x0000000000000000"
		)
	end
end

-- Vehicle enter. timeoutMs must be -1 or >0. seat -2 = any passenger.
function Native.task_enter_vehicle(pet: string, veh: string)
	pcall(
		vise.native.call,
		"TASK::TASK_ENTER_VEHICLE",
		"h,h,i32,i32,f32,i32->",
		pet,
		veh,
		15000,
		-2,
		2.0,
		1
	)
end

function Native.is_seat_free(veh: string, seat: number): boolean
	local ok, free = pcall(vise.native.call, "VEHICLE::IS_VEHICLE_SEAT_FREE", "h,i32->b", veh, seat)
	return ok and free == true
end

function Native.task_leave_any_vehicle(pet: string)
	pcall(vise.native.call, "TASK::TASK_LEAVE_ANY_VEHICLE", "h,i32,i32->", pet, 0, 0)
end

function Native.move_rate(ped: string, rate: number)
	if Native.has("PED::SET_PED_MOVE_RATE_OVERRIDE") then
		pcall(vise.native.call, "PED::SET_PED_MOVE_RATE_OVERRIDE", "h,f32->", ped, rate)
	end
end

-- Aim target via out-buffer (cookbook buf pattern). Returns entity handle or nil.
function Native.free_aim_entity(): string?
	if not Native.has("PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT") then
		return nil
	end
	local out = buffer.create(16)
	local ok, aiming = pcall(
		vise.native.call,
		"PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT",
		"i32,buf->b",
		Native.player_index(),
		out
	)
	if not ok or aiming ~= true then
		-- Fallback: soft-target / interaction target if free-aim out-param fails.
		if Native.has("PLAYER::GET_PLAYER_TARGET_ENTITY") then
			local out2 = buffer.create(16)
			local ok2, has = pcall(
				vise.native.call,
				"PLAYER::GET_PLAYER_TARGET_ENTITY",
				"i32,buf->b",
				Native.player_index(),
				out2
			)
			if ok2 and has == true then
				local ent2 = buffer.readstring(out2, 0, 16)
				if Native.valid_handle(ent2) then
					return ent2
				end
			end
		end
		return nil
	end
	local ent = buffer.readstring(out, 0, 16)
	if Native.valid_handle(ent) then
		return ent
	end
	return nil
end

function Native.is_free_aiming(): boolean
	local ok, aiming = pcall(
		vise.native.call,
		"PLAYER::IS_PLAYER_FREE_AIMING",
		"i32->b",
		Native.player_index()
	)
	return ok and aiming == true
end

function Native.add_blip_for_entity(entity: string): number?
	if not Native.has("MAP::BLIP_ADD_FOR_ENTITY") then
		return nil
	end
	-- Signature from blips docs / world_nav: u32,h,u32,i32,v3,b->i32
	-- style hash: TODO verify companion/animal blip style; 0 used as default.
	local ok, id = pcall(
		vise.native.call,
		"MAP::BLIP_ADD_FOR_ENTITY",
		"u32,h,u32,i32,v3,b->i32",
		0,
		entity,
		0,
		0,
		0.0,
		0.0,
		0.0,
		false
	)
	if ok and type(id) == "number" and id ~= 0 then
		return id
	end
	return nil
end

function Native.remove_blip(blip_id: number)
	if Native.has("MAP::REMOVE_BLIP") then
		-- TODO: confirm whether REMOVE_BLIP wants i32 by-value or pointer in Luau.
		pcall(vise.native.call, "MAP::REMOVE_BLIP", "i32->", blip_id)
	end
end

function Native.queue_create_ped(hash64: string, x: number, y: number, z: number, heading_rad: number): boolean
	if not Native.has("VISE::_CREATE_PED") then
		return false
	end
	local ok, accepted = pcall(
		vise.native.call,
		"VISE::_CREATE_PED",
		"u64,v3,f32->i32",
		hash64,
		x,
		y,
		z,
		heading_rad
	)
	return ok and accepted == 1
end

function Native.find_closest_ped_with_model(
	x: number,
	y: number,
	z: number,
	radius: number,
	hash64: string,
	exclude: string?
): string?
	if not Native.has("PED::GET_CLOSEST_PED") then
		return nil
	end
	local out_ped = buffer.create(16)
	local ok, found = pcall(
		vise.native.call,
		"PED::GET_CLOSEST_PED",
		"v3,f32,b,b,buf,b,b,b,b->b",
		x,
		y,
		z,
		radius,
		true,
		true,
		out_ped,
		false,
		false,
		false,
		false
	)
	if not ok or found ~= true then
		return nil
	end
	local candidate = buffer.readstring(out_ped, 0, 16)
	if not Native.valid_handle(candidate) then
		return nil
	end
	if exclude ~= nil and candidate == exclude then
		return nil
	end
	local model = Native.entity_model(candidate)
	if model ~= nil and string.upper(model) == string.upper(hash64) then
		return candidate
	end
	return nil
end

function Native.deg_to_rad(deg: number): number
	return deg * (math.pi / 180.0)
end

function Native.clamp(v: number, lo: number, hi: number): number
	if v < lo then
		return lo
	end
	if v > hi then
		return hi
	end
	return v
end

function Native.make_key_edge(): (string) -> boolean
	local prev: { [string]: boolean } = {}
	return function(key: string): boolean
		local down = false
		if type(vise.input) == "table" and type(vise.input.is_key_down) == "function" then
			down = vise.input.is_key_down(key) == true
		end
		local was = prev[key] == true
		prev[key] = down
		return down and not was
	end
end

return Native
