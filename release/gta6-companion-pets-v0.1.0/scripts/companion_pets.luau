--!strict
-- gta6-companion-pets v0.1.0 — Chop-style dog & cat companion for GTA VI (VISE / Luau)
-- Author: Abdulkadir Ateş (kadiratesdev)
-- License: MIT
--
-- IMPORTANT: v0.1.0 is UNTESTED in-game. Natives and model names were taken from
-- VISE 1.0.2.1 sources/docs and public wildlife dumps; runtime behaviour may differ.
--
-- Install: place companion_pets.luau and lib/companion_*.luau into the runner's scripts/
-- folder (VISE hot-reloads .luau). Open F6 for the in-script menu; F4/Insert is VISE Menu.
--
-- Never uses vise.gameui.save_* / story save hooks — persistence is vise.storage only.

local Breeds = require("companion_breeds")
local I18n = require("companion_i18n")
local Native = require("companion_native")
local Persist = require("companion_persist")
local Controller = require("companion_controller")

local VERSION = "0.1.0"
local state = Controller.new()
local key_pressed = Native.make_key_edge()
local clock = 0.0
local persist_accum = 0.0

local function lang(): any
	return state.cfg.lang
end

local function toggle_lang()
	state.cfg.lang = if state.cfg.lang == "tr" then "en" else "tr"
	Controller.persist(state)
end

local function handle_command(cmd: string)
	if cmd == "summon" then
		if state.handle ~= nil then
			Controller.dismiss(state)
		else
			Controller.begin_summon(state, clock)
		end
	elseif cmd == "follow" then
		Controller.issue_follow(state)
	elseif cmd == "sit" then
		Controller.issue_sit(state)
	elseif cmd == "come" then
		Controller.issue_come(state)
	elseif cmd == "attack" then
		Controller.issue_attack(state)
	elseif cmd == "stand_down" then
		Controller.issue_stand_down(state)
	elseif cmd == "feed" then
		Controller.issue_feed(state)
	elseif cmd == "pet" then
		Controller.issue_pet(state)
	elseif cmd == "fetch" then
		Controller.set_toast(state, I18n.t(lang(), "fetch_cut"), 3.0)
	end
end

-- Optional Extensions menu (vise-menu bridge) when available.
local menu_bridge_ok = false
local bridge: any = nil
do
	local ok, MenuBridge = pcall(require, "menu_bridge")
	if ok and type(MenuBridge) == "table" and type(MenuBridge.new) == "function" then
		bridge = MenuBridge.new()
		local page = bridge:add_menu(
			"companion_pets",
			"Companion Pets",
			"Chop-style dog & cat companion (v" .. VERSION .. ")"
		)
		page:add_action("summon", "Summon / Dismiss", "Spawn or remove the pet", function()
			handle_command("summon")
		end)
		page:add_action("follow", "Follow", "Pet follows the player", function()
			handle_command("follow")
		end)
		page:add_action("sit", "Sit / Stay", "Pet stays in place", function()
			handle_command("sit")
		end)
		page:add_action("come", "Come", "Pet comes to the player", function()
			handle_command("come")
		end)
		page:add_action("attack", "Attack", "Attack free-aim / last target", function()
			handle_command("attack")
		end)
		page:add_action("stand_down", "Stand down", "Stop attacking", function()
			handle_command("stand_down")
		end)
		page:add_toggle("hud", "Show HUD", "Needs meters overlay", state.cfg.show_hud, function(on: boolean)
			state.cfg.show_hud = on
			Controller.persist(state)
		end)
		page:add_toggle("invincible", "Invincible pet", "ENTITY::SET_ENTITY_INVINCIBLE", state.cfg.invincible, function(on: boolean)
			state.cfg.invincible = on
			if state.handle ~= nil then
				Native.set_invincible(state.handle, on)
			end
			Controller.persist(state)
		end)
		bridge:sync(true)
		menu_bridge_ok = true
		vise.log("companion_pets: menu_bridge mounted")
	else
		vise.log("companion_pets: menu_bridge unavailable; using F6 overlay only")
	end
end

vise.on_unload(function(reason: string)
	-- Keep storage; only despawn live ped so we do not orphan mission entities.
	if state.handle ~= nil then
		Controller.clear_blip(state)
		if Native.entity_exists(state.handle) then
			Native.clear_tasks(state.handle, true)
			Native.delete_entity(state.handle)
		end
		state.handle = nil
	end
	vise.log("companion_pets: unload (" .. tostring(reason) .. ")")
end)

vise.log(
	string.format(
		"companion_pets v%s loaded (lang=%s natives=%s breeds=%d) — UNTESTED IN-GAME",
		VERSION,
		state.cfg.lang,
		tostring(Native.available()),
		#Breeds.ALL
	)
)

vise.on_tick(function(dt: number)
	local step = Native.clamp(if dt > 0.0 then dt else (1.0 / 60.0), 0.001, 0.25)
	clock += step

	if menu_bridge_ok and bridge ~= nil then
		bridge:poll()
	end

	local cfg = state.cfg
	if key_pressed(cfg.key_menu) then
		state.menu_open = not state.menu_open
	end
	if key_pressed(cfg.key_summon) then
		handle_command("summon")
	end
	if key_pressed(cfg.key_follow) then
		handle_command("follow")
	end
	if key_pressed(cfg.key_sit) then
		handle_command("sit")
	end
	if key_pressed(cfg.key_come) then
		handle_command("come")
	end
	if key_pressed(cfg.key_attack) then
		handle_command("attack")
	end
	if key_pressed(cfg.key_stand_down) then
		handle_command("stand_down")
	end
	if key_pressed(cfg.key_feed) then
		handle_command("feed")
	end
	if key_pressed(cfg.key_pet) then
		handle_command("pet")
	end

	Controller.tick(state, step, clock)

	persist_accum += step
	if persist_accum >= 10.0 then
		persist_accum = 0.0
		if state.handle ~= nil then
			Controller.persist(state)
		end
	end
end)

-- In-script overlay menu (does not conflict with VISE Menu F4).
vise.ui.on_menu(function()
	if not state.menu_open then
		return
	end

	local L = lang()
	vise.ui.push_color("title_bg", 0.12, 0.18, 0.14, 0.96)
	vise.ui.push_color("border", 0.45, 0.72, 0.48, 0.90)
	vise.ui.push_color("button", 0.16, 0.24, 0.18, 0.92)
	vise.ui.push_color("button_hover", 0.28, 0.48, 0.32, 0.96)

	vise.ui.window(I18n.t(L, "mod_title") .. " v" .. VERSION, function()
		vise.ui.text(I18n.t(L, "untested"))
		vise.ui.text(state.status)
		if state.toast ~= nil then
			vise.ui.text(state.toast)
		end
		vise.ui.separator()

		if vise.ui.button(I18n.t(L, "lang_toggle")) then
			toggle_lang()
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "adopt")) then
			Controller.begin_summon(state, clock)
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "dismiss")) then
			Controller.dismiss(state)
		end

		vise.ui.separator()
		vise.ui.text(
			string.format(
				"%s: %s",
				I18n.t(L, "species_dog") .. "/" .. I18n.t(L, "species_cat"),
				if state.species == "cat" then I18n.t(L, "species_cat") else I18n.t(L, "species_dog")
			)
		)
		if vise.ui.button(I18n.t(L, "species_dog")) then
			Controller.set_species(state, "dog")
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "species_cat")) then
			Controller.set_species(state, "cat")
		end

		vise.ui.text(
			string.format(
				"%s: %s",
				I18n.t(L, "breed"),
				Breeds.label(state.breed, state.cfg.lang)
			)
		)
		if vise.ui.button(I18n.t(L, "prev_breed")) then
			Controller.cycle_breed(state, -1)
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "next_breed")) then
			Controller.cycle_breed(state, 1)
		end

		vise.ui.text(string.format("%s: %s", I18n.t(L, "name"), state.name))
		if vise.ui.button(I18n.t(L, "prev_name")) then
			Controller.cycle_name(state, -1)
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "next_name")) then
			Controller.cycle_name(state, 1)
		end

		vise.ui.separator()
		if vise.ui.button(I18n.t(L, "cmd_follow")) then
			handle_command("follow")
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "cmd_sit")) then
			handle_command("sit")
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "cmd_come")) then
			handle_command("come")
		end

		if vise.ui.button(I18n.t(L, "cmd_attack")) then
			handle_command("attack")
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "cmd_stand_down")) then
			handle_command("stand_down")
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "cmd_feed")) then
			handle_command("feed")
		end
		vise.ui.same_line()
		if vise.ui.button(I18n.t(L, "cmd_pet")) then
			handle_command("pet")
		end

		if vise.ui.button(I18n.t(L, "cmd_fetch")) then
			handle_command("fetch")
		end

		vise.ui.separator()
		local next_hud, hud_changed = vise.ui.checkbox(I18n.t(L, "opt_hud"), state.cfg.show_hud)
		if hud_changed then
			state.cfg.show_hud = next_hud
			Controller.persist(state)
		end
		local next_inv, inv_changed = vise.ui.checkbox(I18n.t(L, "opt_invincible"), state.cfg.invincible)
		if inv_changed then
			state.cfg.invincible = next_inv
			if state.handle ~= nil then
				Native.set_invincible(state.handle, next_inv)
			end
			Controller.persist(state)
		end
		local next_blip, blip_changed = vise.ui.checkbox(I18n.t(L, "opt_blip"), state.cfg.show_blip)
		if blip_changed then
			state.cfg.show_blip = next_blip
			if next_blip then
				Controller.attach_blip(state)
			else
				Controller.clear_blip(state)
			end
			Controller.persist(state)
		end
		local next_veh, veh_changed =
			vise.ui.checkbox(I18n.t(L, "opt_vehicle"), state.cfg.vehicle_passenger)
		if veh_changed then
			state.cfg.vehicle_passenger = next_veh
			Controller.persist(state)
		end
		local next_nap, nap_changed = vise.ui.checkbox(
			I18n.t(L, "opt_never_attack_player"),
			state.cfg.never_attack_player
		)
		if nap_changed then
			state.cfg.never_attack_player = next_nap
			Controller.persist(state)
		end
		local next_atk, atk_changed =
			vise.ui.checkbox(I18n.t(L, "opt_attack_enabled"), state.cfg.attack_enabled)
		if atk_changed then
			state.cfg.attack_enabled = next_atk
			Controller.persist(state)
		end

		vise.ui.separator()
		vise.ui.text(
			string.format(
				"%s: %.0f  |  %s: %.0f",
				I18n.t(L, "hunger"),
				state.hunger,
				I18n.t(L, "affection"),
				state.affection
			)
		)
		vise.ui.text(I18n.t(L, "help_keys"))
		vise.ui.text("model: " .. state.breed.model)
	end, {
		x = 48,
		y = 48,
		w = 420,
		h = 520,
		bg = { 0.06, 0.09, 0.07, 0.92 },
	})

	vise.ui.pop_color(4)
end)

vise.ui.on_hud(function()
	if not state.cfg.show_hud then
		return
	end
	local L = lang()
	local x = 24
	local y = 220
	local w = 300
	local h = 78

	vise.ui.draw_rect(x, y, w, h, 0.05, 0.08, 0.06, 0.82, 8.0)
	vise.ui.draw_rect(x, y, 4, h, 0.45, 0.78, 0.50, 0.95, 2.0)
	vise.ui.draw_text(
		x + 12,
		y + 8,
		string.format("%s — %s", I18n.t(L, "mod_title"), state.name),
		0.82,
		0.95,
		0.84,
		1.0
	)
	vise.ui.draw_text(
		x + 12,
		y + 28,
		string.format(
			"%s %.0f  |  %s %.0f  |  %s",
			I18n.t(L, "hunger"),
			state.hunger,
			I18n.t(L, "affection"),
			state.affection,
			state.status
		),
		0.92,
		0.94,
		0.90,
		1.0
	)
	local line3 = if state.toast ~= nil then state.toast else I18n.t(L, "help_keys")
	vise.ui.draw_text(x + 12, y + 50, line3, 0.70, 0.78, 0.72, 0.95)
end)
