--!strict
-- Persistence via vise.storage only (never GameUI.save_* / story saves).

local Persist = {}

export type SavedPet = {
	name: string,
	breed_id: string,
	species: string,
	hunger: number,
	affection: number,
}

export type SavedConfig = {
	lang: string,
	show_hud: boolean,
	invincible: boolean,
	show_blip: boolean,
	vehicle_passenger: boolean,
	never_attack_player: boolean,
	attack_enabled: boolean,
	key_menu: string,
	key_summon: string,
	key_follow: string,
	key_sit: string,
	key_come: string,
	key_attack: string,
	key_stand_down: string,
	key_feed: string,
	key_pet: string,
}

local DEFAULT_CONFIG: SavedConfig = {
	lang = "tr",
	show_hud = true,
	invincible = true,
	show_blip = true,
	vehicle_passenger = true,
	never_attack_player = true,
	attack_enabled = true,
	key_menu = "F6",
	key_summon = "F8",
	key_follow = "NUMPAD1",
	key_sit = "NUMPAD2",
	key_come = "NUMPAD3",
	key_attack = "NUMPAD4",
	key_stand_down = "NUMPAD5",
	key_feed = "NUMPAD6",
	key_pet = "NUMPAD7",
}

local function load_bool(key: string, fallback: boolean): boolean
	local v = vise.storage.get(key)
	return if type(v) == "boolean" then v else fallback
end

local function load_string(key: string, fallback: string): string
	local v = vise.storage.get(key)
	return if type(v) == "string" and #v > 0 then v else fallback
end

local function load_number(key: string, fallback: number): number
	local v = vise.storage.get(key)
	return if type(v) == "number" then v else fallback
end

local function clamp(v: number, lo: number, hi: number): number
	if v < lo then
		return lo
	end
	if v > hi then
		return hi
	end
	return v
end

function Persist.defaults(): SavedConfig
	local copy: SavedConfig = {
		lang = DEFAULT_CONFIG.lang,
		show_hud = DEFAULT_CONFIG.show_hud,
		invincible = DEFAULT_CONFIG.invincible,
		show_blip = DEFAULT_CONFIG.show_blip,
		vehicle_passenger = DEFAULT_CONFIG.vehicle_passenger,
		never_attack_player = DEFAULT_CONFIG.never_attack_player,
		attack_enabled = DEFAULT_CONFIG.attack_enabled,
		key_menu = DEFAULT_CONFIG.key_menu,
		key_summon = DEFAULT_CONFIG.key_summon,
		key_follow = DEFAULT_CONFIG.key_follow,
		key_sit = DEFAULT_CONFIG.key_sit,
		key_come = DEFAULT_CONFIG.key_come,
		key_attack = DEFAULT_CONFIG.key_attack,
		key_stand_down = DEFAULT_CONFIG.key_stand_down,
		key_feed = DEFAULT_CONFIG.key_feed,
		key_pet = DEFAULT_CONFIG.key_pet,
	}
	return copy
end

function Persist.load_config(): SavedConfig
	local cfg = Persist.defaults()
	cfg.lang = load_string("lang", cfg.lang)
	if cfg.lang ~= "tr" and cfg.lang ~= "en" then
		cfg.lang = "tr"
	end
	cfg.show_hud = load_bool("show_hud", cfg.show_hud)
	cfg.invincible = load_bool("invincible", cfg.invincible)
	cfg.show_blip = load_bool("show_blip", cfg.show_blip)
	cfg.vehicle_passenger = load_bool("vehicle_passenger", cfg.vehicle_passenger)
	cfg.never_attack_player = load_bool("never_attack_player", cfg.never_attack_player)
	cfg.attack_enabled = load_bool("attack_enabled", cfg.attack_enabled)
	cfg.key_menu = load_string("key_menu", cfg.key_menu)
	cfg.key_summon = load_string("key_summon", cfg.key_summon)
	cfg.key_follow = load_string("key_follow", cfg.key_follow)
	cfg.key_sit = load_string("key_sit", cfg.key_sit)
	cfg.key_come = load_string("key_come", cfg.key_come)
	cfg.key_attack = load_string("key_attack", cfg.key_attack)
	cfg.key_stand_down = load_string("key_stand_down", cfg.key_stand_down)
	cfg.key_feed = load_string("key_feed", cfg.key_feed)
	cfg.key_pet = load_string("key_pet", cfg.key_pet)
	return cfg
end

function Persist.save_config(cfg: SavedConfig)
	vise.storage.set("lang", cfg.lang)
	vise.storage.set("show_hud", cfg.show_hud)
	vise.storage.set("invincible", cfg.invincible)
	vise.storage.set("show_blip", cfg.show_blip)
	vise.storage.set("vehicle_passenger", cfg.vehicle_passenger)
	vise.storage.set("never_attack_player", cfg.never_attack_player)
	vise.storage.set("attack_enabled", cfg.attack_enabled)
	vise.storage.set("key_menu", cfg.key_menu)
	vise.storage.set("key_summon", cfg.key_summon)
	vise.storage.set("key_follow", cfg.key_follow)
	vise.storage.set("key_sit", cfg.key_sit)
	vise.storage.set("key_come", cfg.key_come)
	vise.storage.set("key_attack", cfg.key_attack)
	vise.storage.set("key_stand_down", cfg.key_stand_down)
	vise.storage.set("key_feed", cfg.key_feed)
	vise.storage.set("key_pet", cfg.key_pet)
end

function Persist.load_pet(): SavedPet?
	local name = vise.storage.get("pet_name")
	local breed_id = vise.storage.get("pet_breed_id")
	local species = vise.storage.get("pet_species")
	if type(name) ~= "string" or type(breed_id) ~= "string" or type(species) ~= "string" then
		return nil
	end
	return {
		name = name,
		breed_id = breed_id,
		species = species,
		hunger = clamp(load_number("pet_hunger", 80.0), 0.0, 100.0),
		affection = clamp(load_number("pet_affection", 80.0), 0.0, 100.0),
	}
end

function Persist.save_pet(pet: SavedPet)
	vise.storage.set("pet_name", pet.name)
	vise.storage.set("pet_breed_id", pet.breed_id)
	vise.storage.set("pet_species", pet.species)
	vise.storage.set("pet_hunger", pet.hunger)
	vise.storage.set("pet_affection", pet.affection)
end

function Persist.clear_pet()
	vise.storage.remove("pet_name")
	vise.storage.remove("pet_breed_id")
	vise.storage.remove("pet_species")
	vise.storage.remove("pet_hunger")
	vise.storage.remove("pet_affection")
end

return Persist
