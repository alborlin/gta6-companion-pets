--!strict
-- Spawn, AI commands, vehicle sync, needs, combat for Companion Pets.

local Breeds = require("companion_breeds")
local Native = require("companion_native")
local Persist = require("companion_persist")
local I18n = require("companion_i18n")

export type PetMode = "idle" | "follow" | "stay" | "come" | "attack" | "vehicle" | "spawning" | "dismissed"

export type Controller = {
	cfg: Persist.SavedConfig,
	name: string,
	breed: Breeds.BreedEntry,
	name_index: number,
	breed_index: number,
	species: string,
	handle: string?,
	blip: number?,
	mode: PetMode,
	hunger: number,
	affection: number,
	last_target: string?,
	spawn_deadline: number,
	spawn_x: number,
	spawn_y: number,
	spawn_z: number,
	spawn_hash: string,
	feed_cooldown: number,
	pet_cooldown: number,
	follow_reissue: number,
	vehicle_latched: boolean,
	status: string,
	toast: string?,
	toast_t: number,
	menu_open: boolean,
}

local HUNGER_DECAY_PER_S = 0.15
local AFFECTION_DECAY_PER_S = 0.08
local FEED_COOLDOWN_S = 8.0
local PET_COOLDOWN_S = 4.0
local FEED_AMOUNT = 28.0
local PET_AMOUNT = 18.0
local OBEY_HUNGER_FLOOR = 25.0
local OBEY_AFFECTION_FLOOR = 25.0
local SPAWN_TIMEOUT_S = 4.0
local FOLLOW_REFRESH_S = 2.5

local Controller = {}

local function now(): number
	-- Approximate monotonic clock from tick accumulation is preferred; callers pass dt.
	return 0.0
end

function Controller.new(): Controller
	local cfg = Persist.load_config()
	local saved = Persist.load_pet()
	local breed = Breeds.default_dog()
	local species = "dog"
	local name = "Chop"
	local hunger = 80.0
	local affection = 80.0
	if saved ~= nil then
		local found = Breeds.find(saved.breed_id)
		if found ~= nil then
			breed = found
			species = found.species
		end
		name = saved.name
		hunger = saved.hunger
		affection = saved.affection
	end

	local breed_list = if species == "cat" then Breeds.CATS else Breeds.DOGS
	local breed_index = 1
	for i, e in ipairs(breed_list) do
		if e.id == breed.id then
			breed_index = i
			break
		end
	end

	local presets = I18n.name_presets(cfg.lang :: any)
	local name_index = 1
	for i, n in ipairs(presets) do
		if n == name then
			name_index = i
			break
		end
	end

	return {
		cfg = cfg,
		name = name,
		breed = breed,
		name_index = name_index,
		breed_index = breed_index,
		species = species,
		handle = nil,
		blip = nil,
		mode = "dismissed",
		hunger = hunger,
		affection = affection,
		last_target = nil,
		spawn_deadline = 0.0,
		spawn_x = 0.0,
		spawn_y = 0.0,
		spawn_z = 0.0,
		spawn_hash = breed.hash64,
		feed_cooldown = 0.0,
		pet_cooldown = 0.0,
		follow_reissue = 0.0,
		vehicle_latched = false,
		status = I18n.t(cfg.lang :: any, "mod_ready"),
		toast = nil,
		toast_t = 0.0,
		menu_open = false,
	}
end

function Controller.set_toast(self: Controller, msg: string, seconds: number?)
	self.toast = msg
	self.toast_t = if seconds ~= nil then seconds else 2.2
end

function Controller.persist(self: Controller)
	Persist.save_config(self.cfg)
	Persist.save_pet({
		name = self.name,
		breed_id = self.breed.id,
		species = self.species,
		hunger = self.hunger,
		affection = self.affection,
	})
end

function Controller.obey_multiplier(self: Controller): number
	local mult = 1.0
	if self.hunger < OBEY_HUNGER_FLOOR then
		mult *= 0.55
	end
	if self.affection < OBEY_AFFECTION_FLOOR then
		mult *= 0.55
	end
	return Native.clamp(mult, 0.35, 1.0)
end

function Controller.breed_list(self: Controller): { Breeds.BreedEntry }
	if self.species == "cat" then
		return Breeds.CATS
	end
	return Breeds.DOGS
end

function Controller.set_species(self: Controller, species: string)
	if species ~= "dog" and species ~= "cat" then
		return
	end
	self.species = species
	local list = Controller.breed_list(self)
	self.breed_index = 1
	self.breed = list[1]
	Controller.persist(self)
end

function Controller.cycle_breed(self: Controller, delta: number)
	local list = Controller.breed_list(self)
	local n = #list
	if n == 0 then
		return
	end
	local idx = ((self.breed_index - 1 + delta) % n) + 1
	if idx < 1 then
		idx = n
	end
	self.breed_index = idx
	self.breed = list[idx]
	Controller.persist(self)
end

function Controller.cycle_name(self: Controller, delta: number)
	local presets = I18n.name_presets(self.cfg.lang :: any)
	local n = #presets
	if n == 0 then
		return
	end
	local idx = ((self.name_index - 1 + delta) % n) + 1
	self.name_index = idx
	self.name = presets[idx]
	Controller.persist(self)
end

function Controller.clear_blip(self: Controller)
	if self.blip ~= nil then
		Native.remove_blip(self.blip)
		self.blip = nil
	end
end

function Controller.attach_blip(self: Controller)
	Controller.clear_blip(self)
	if self.cfg.show_blip and self.handle ~= nil then
		self.blip = Native.add_blip_for_entity(self.handle)
	end
end

function Controller.dismiss(self: Controller)
	if self.handle ~= nil and Native.entity_exists(self.handle) then
		Controller.clear_blip(self)
		Native.clear_tasks(self.handle, true)
		Native.delete_entity(self.handle)
	end
	self.handle = nil
	self.mode = "dismissed"
	self.vehicle_latched = false
	self.last_target = nil
	local lang = self.cfg.lang :: any
	self.status = I18n.t(lang, "status_dismissed")
	Controller.set_toast(self, I18n.format(lang, "toast_dismissed", { name = self.name }))
	Controller.persist(self)
end

function Controller.begin_summon(self: Controller, clock: number)
	if not Native.available() or not Native.has("VISE::_CREATE_PED") then
		self.status = I18n.t(self.cfg.lang :: any, "status_spawn_fail")
		return
	end
	local player = Native.player_ped()
	if player == nil then
		self.status = I18n.t(self.cfg.lang :: any, "status_spawn_fail")
		return
	end
	if self.handle ~= nil then
		Controller.dismiss(self)
	end

	local ok, px, py, pz = Native.entity_coords(player)
	if not ok then
		self.status = I18n.t(self.cfg.lang :: any, "status_spawn_fail")
		return
	end
	local ok_h, heading = Native.entity_heading(player)
	local hdg = if ok_h then heading else 0.0
	local rad = Native.deg_to_rad(hdg)
	-- Spawn slightly behind the player.
	local sx = px - math.sin(rad) * 2.0
	local sy = py + math.cos(rad) * 2.0
	local sz = pz

	self.spawn_x = sx
	self.spawn_y = sy
	self.spawn_z = sz
	self.spawn_hash = self.breed.hash64
	self.spawn_deadline = clock + SPAWN_TIMEOUT_S
	self.mode = "spawning"
	self.status = I18n.t(self.cfg.lang :: any, "status_spawning")

	local queued = Native.queue_create_ped(self.spawn_hash, sx, sy, sz, rad)
	if not queued then
		self.mode = "dismissed"
		self.status = I18n.t(self.cfg.lang :: any, "status_spawn_fail")
	end
end

function Controller.configure_spawned(self: Controller, ped: string)
	Native.set_mission_entity(ped, true, true)
	Native.set_visible(ped, true)
	Native.set_blocking_events(ped, false)
	Native.setup_pet_relationship(ped)
	if self.cfg.invincible then
		Native.set_invincible(ped, true)
	end
	self.handle = ped
	Controller.attach_blip(self)
	self.mode = "follow"
	self.status = I18n.t(self.cfg.lang :: any, "status_following")
	Controller.set_toast(
		self,
		I18n.format(self.cfg.lang :: any, "toast_summoned", { name = self.name })
	)
	Controller.issue_follow(self)
	Controller.persist(self)
end

function Controller.poll_spawn(self: Controller, clock: number)
	if self.mode ~= "spawning" then
		return
	end
	local player = Native.player_ped()
	local found = Native.find_closest_ped_with_model(
		self.spawn_x,
		self.spawn_y,
		self.spawn_z,
		6.0,
		self.spawn_hash,
		player
	)
	if found ~= nil then
		Controller.configure_spawned(self, found)
		return
	end
	if clock >= self.spawn_deadline then
		self.mode = "dismissed"
		self.status = I18n.t(self.cfg.lang :: any, "status_spawn_fail")
	end
end

function Controller.issue_follow(self: Controller)
	local ped = self.handle
	local player = Native.player_ped()
	if ped == nil or player == nil or not Native.entity_exists(ped) then
		return
	end
	Native.clear_tasks(ped, false)
	local speed = 1.6 + 1.4 * Controller.obey_multiplier(self)
	Native.task_follow(ped, player, speed)
	Native.move_rate(ped, 0.7 + 0.5 * Controller.obey_multiplier(self))
	self.mode = "follow"
	self.status = I18n.t(self.cfg.lang :: any, "status_following")
	if Controller.obey_multiplier(self) < 0.9 then
		self.status = I18n.t(self.cfg.lang :: any, "status_obey_slow")
	end
end

function Controller.issue_sit(self: Controller)
	local ped = self.handle
	if ped == nil or not Native.entity_exists(ped) then
		return
	end
	-- Animal-specific sit scenarios are not catalogued for dogs/cats in VISE.
	-- Use verified TASK_STAND_STILL as stay; TODO: bind animal sit scenario hash if discovered.
	Native.clear_tasks(ped, false)
	Native.task_stand_still(ped)
	self.mode = "stay"
	self.status = I18n.t(self.cfg.lang :: any, "status_staying")
end

function Controller.issue_come(self: Controller)
	local ped = self.handle
	local player = Native.player_ped()
	if ped == nil or player == nil or not Native.entity_exists(ped) then
		return
	end
	Native.clear_tasks(ped, false)
	local speed = 2.0 + 2.0 * Controller.obey_multiplier(self)
	Native.task_go_to_entity(ped, player, speed)
	self.mode = "come"
	self.status = I18n.t(self.cfg.lang :: any, "status_coming")
end

function Controller.issue_attack(self: Controller)
	if not self.cfg.attack_enabled then
		return
	end
	local ped = self.handle
	local player = Native.player_ped()
	if ped == nil or player == nil or not Native.entity_exists(ped) then
		return
	end
	local target = Native.free_aim_entity()
	if target == nil then
		target = self.last_target
	end
	if target == nil or not Native.entity_exists(target) or not Native.is_ped(target) then
		self.status = I18n.t(self.cfg.lang :: any, "status_no_target")
		return
	end
	if self.cfg.never_attack_player and target == player then
		self.status = I18n.t(self.cfg.lang :: any, "status_no_target")
		return
	end

	self.last_target = target
	Native.clear_tasks(ped, false)
	if self.species == "cat" then
		-- Cats: prefer animal charge / soft engage; full combat may look wrong.
		Native.task_animal_charge(ped, target)
	else
		Native.task_combat_ped(ped, target, 0)
	end
	self.mode = "attack"
	self.status = I18n.t(self.cfg.lang :: any, "status_attacking")
	Controller.set_toast(
		self,
		I18n.format(self.cfg.lang :: any, "toast_attack", { name = self.name })
	)
end

function Controller.issue_stand_down(self: Controller)
	local ped = self.handle
	if ped == nil or not Native.entity_exists(ped) then
		return
	end
	Native.clear_tasks(ped, false)
	self.last_target = nil
	Controller.set_toast(
		self,
		I18n.format(self.cfg.lang :: any, "toast_stand_down", { name = self.name })
	)
	Controller.issue_follow(self)
end

function Controller.issue_feed(self: Controller)
	if self.feed_cooldown > 0.0 then
		return
	end
	-- Inventory pet-treat consumption is not exposed via verified VISE inventory paths for animals.
	-- v0.1.0 uses a cooldown-only feed that restores hunger.
	self.hunger = Native.clamp(self.hunger + FEED_AMOUNT, 0.0, 100.0)
	self.feed_cooldown = FEED_COOLDOWN_S
	self.status = I18n.t(self.cfg.lang :: any, "status_fed")
	Controller.persist(self)
end

function Controller.issue_pet(self: Controller)
	if self.pet_cooldown > 0.0 then
		return
	end
	local ped = self.handle
	local player = Native.player_ped()
	if ped == nil or player == nil then
		return
	end
	local ok_a, ax, ay, az = Native.entity_coords(ped)
	local ok_b, bx, by, bz = Native.entity_coords(player)
	if not ok_a or not ok_b then
		return
	end
	local dx, dy, dz = ax - bx, ay - by, az - bz
	local dist = math.sqrt(dx * dx + dy * dy + dz * dz)
	if dist > 3.0 then
		return
	end
	self.affection = Native.clamp(self.affection + PET_AMOUNT, 0.0, 100.0)
	self.pet_cooldown = PET_COOLDOWN_S
	self.status = I18n.t(self.cfg.lang :: any, "status_petted")
	Controller.persist(self)
end

function Controller.sync_vehicle(self: Controller)
	if not self.cfg.vehicle_passenger then
		return
	end
	local ped = self.handle
	local player = Native.player_ped()
	if ped == nil or player == nil or not Native.entity_exists(ped) then
		return
	end

	local player_in = Native.is_in_any_vehicle(player)
	local pet_in = Native.is_in_any_vehicle(ped)

	if player_in and not pet_in and not self.vehicle_latched then
		local veh = Native.current_vehicle(player)
		if veh ~= nil then
			-- Prefer any free passenger seat (-2). Driver seat avoided.
			if Native.is_seat_free(veh, -2) or Native.is_seat_free(veh, 0) then
				Native.clear_tasks(ped, false)
				Native.task_enter_vehicle(ped, veh)
				self.vehicle_latched = true
				self.mode = "vehicle"
				self.status = I18n.t(self.cfg.lang :: any, "status_vehicle")
			end
		end
	elseif (not player_in) and pet_in then
		Native.task_leave_any_vehicle(ped)
		self.vehicle_latched = false
		Controller.issue_follow(self)
	elseif not player_in then
		self.vehicle_latched = false
	end
end

function Controller.tick_needs(self: Controller, dt: number)
	self.hunger = Native.clamp(self.hunger - HUNGER_DECAY_PER_S * dt, 0.0, 100.0)
	self.affection = Native.clamp(self.affection - AFFECTION_DECAY_PER_S * dt, 0.0, 100.0)
	if self.feed_cooldown > 0.0 then
		self.feed_cooldown = math.max(0.0, self.feed_cooldown - dt)
	end
	if self.pet_cooldown > 0.0 then
		self.pet_cooldown = math.max(0.0, self.pet_cooldown - dt)
	end
end

function Controller.ensure_alive(self: Controller)
	if self.handle == nil then
		return
	end
	if not Native.entity_exists(self.handle) then
		Controller.clear_blip(self)
		self.handle = nil
		self.mode = "dismissed"
		self.status = I18n.t(self.cfg.lang :: any, "status_dismissed")
	end
end

function Controller.tick(self: Controller, dt: number, clock: number)
	if self.toast_t > 0.0 then
		self.toast_t -= dt
		if self.toast_t <= 0.0 then
			self.toast = nil
			self.toast_t = 0.0
		end
	end

	Controller.poll_spawn(self, clock)
	Controller.ensure_alive(self)

	if self.handle == nil then
		return
	end

	Controller.tick_needs(self, dt)
	Controller.sync_vehicle(self)

	-- Track free-aim ped as last target while aiming.
	if Native.is_free_aiming() then
		local aimed = Native.free_aim_entity()
		if aimed ~= nil and Native.is_ped(aimed) then
			local player = Native.player_ped()
			if not (self.cfg.never_attack_player and player ~= nil and aimed == player) then
				self.last_target = aimed
			end
		end
	end

	if self.mode == "follow" then
		self.follow_reissue -= dt
		if self.follow_reissue <= 0.0 then
			self.follow_reissue = FOLLOW_REFRESH_S
			Controller.issue_follow(self)
		end
	end

	-- Periodic persistence of meters.
	-- (Cheap: every ~5s via follow refresh path when summoned.)
	if self.follow_reissue <= 0.05 then
		Controller.persist(self)
	end
end

-- silence unused local
local _ = now

return Controller
