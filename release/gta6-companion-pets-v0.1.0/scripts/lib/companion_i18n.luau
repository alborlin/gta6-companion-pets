--!strict
-- Companion Pets i18n (Turkish primary, English fallback)

export type Lang = "tr" | "en"

local I18n = {}

local STRINGS: { [string]: { tr: string, en: string } } = {
	mod_title = { tr = "Yoldaş Hayvanlar", en = "Companion Pets" },
	mod_ready = { tr = "Hazır", en = "Ready" },
	lang_toggle = { tr = "Dil: Türkçe", en = "Language: English" },
	adopt = { tr = "Sahiplen / Çağır", en = "Adopt / Summon" },
	dismiss = { tr = "Gönder", en = "Dismiss" },
	species_dog = { tr = "Köpek", en = "Dog" },
	species_cat = { tr = "Kedi", en = "Cat" },
	breed = { tr = "Irk", en = "Breed" },
	name = { tr = "İsim", en = "Name" },
	next_breed = { tr = "Sonraki ırk", en = "Next breed" },
	prev_breed = { tr = "Önceki ırk", en = "Previous breed" },
	next_name = { tr = "Sonraki isim", en = "Next name" },
	prev_name = { tr = "Önceki isim", en = "Previous name" },
	cmd_follow = { tr = "Takip et", en = "Follow" },
	cmd_sit = { tr = "Otur / Bekle", en = "Sit / Stay" },
	cmd_come = { tr = "Gel", en = "Come" },
	cmd_attack = { tr = "Saldır", en = "Attack" },
	cmd_stand_down = { tr = "Bırak / Geri çekil", en = "Stand down" },
	cmd_feed = { tr = "Besle", en = "Feed" },
	cmd_pet = { tr = "Sev", en = "Pet" },
	cmd_fetch = { tr = "Ara / Getir (yok)", en = "Fetch (unavailable)" },
	hunger = { tr = "Açlık", en = "Hunger" },
	affection = { tr = "Sevgi", en = "Affection" },
	status_following = { tr = "Takip ediyor", en = "Following" },
	status_staying = { tr = "Bekliyor", en = "Staying" },
	status_coming = { tr = "Geliyor", en = "Coming" },
	status_attacking = { tr = "Saldırıyor", en = "Attacking" },
	status_vehicle = { tr = "Araçta", en = "In vehicle" },
	status_dismissed = { tr = "Gönderildi", en = "Dismissed" },
	status_spawning = { tr = "Çağrılıyor…", en = "Spawning…" },
	status_spawn_fail = { tr = "Çağırma başarısız", en = "Spawn failed" },
	status_no_target = { tr = "Hedef yok", en = "No target" },
	status_fed = { tr = "Beslendi", en = "Fed" },
	status_petted = { tr = "Sevildi", en = "Petted" },
	status_obey_slow = { tr = "İtaat yavaş (ihtiyaçlar düşük)", en = "Slow to obey (needs low)" },
	opt_invincible = { tr = "Ölümsüzlük", en = "Invincibility" },
	opt_blip = { tr = "Harita işareti", en = "Map blip" },
	opt_hud = { tr = "HUD göster", en = "Show HUD" },
	opt_vehicle = { tr = "Araç yolcusu", en = "Vehicle passenger" },
	opt_never_attack_player = { tr = "Oyuncuya asla saldırma", en = "Never attack player" },
	opt_attack_enabled = { tr = "Saldırı komutu", en = "Attack command" },
	toast_summoned = { tr = "{name} çağrıldı", en = "{name} summoned" },
	toast_dismissed = { tr = "{name} gönderildi", en = "{name} dismissed" },
	toast_attack = { tr = "{name} hedefe gidiyor", en = "{name} engaging target" },
	toast_stand_down = { tr = "{name} geri çekildi", en = "{name} stood down" },
	help_keys = {
		tr = "F6 menü | F8 çağır/gönder | N1 takip N2 otur N3 gel N4 saldır N5 bırak N6 besle N7 sev",
		en = "F6 menu | F8 summon/dismiss | N1 follow N2 sit N3 come N4 attack N5 stop N6 feed N7 pet",
	},
	fetch_cut = {
		tr = "Ara/Getir: v0.1.0'da doğrulanmış getir görevi yok",
		en = "Fetch: no verified retrieve task in v0.1.0",
	},
	untested = {
		tr = "UYARI: Oyunda test edilmedi",
		en = "WARNING: Untested in-game",
	},
}

I18n.NAME_PRESETS_TR = {
	"Chop",
	"Max",
	"Pamuk",
	"Boncuk",
	"Kara",
	"Lokum",
	"Tekir",
	"Zeytin",
	"Mırmır",
	"Karamel",
	"Duman",
	"Fındık",
	"Pasha",
	"Luna",
	"Rex",
	"Mia",
}

I18n.NAME_PRESETS_EN = {
	"Chop",
	"Max",
	"Buddy",
	"Luna",
	"Shadow",
	"Daisy",
	"Rex",
	"Milo",
	"Coco",
	"Pepper",
	"Scout",
	"Nala",
	"Ace",
	"Bella",
	"Rocky",
	"Willow",
}

function I18n.t(lang: Lang, key: string): string
	local row = STRINGS[key]
	if row == nil then
		return key
	end
	if lang == "tr" then
		return row.tr
	end
	return row.en
end

function I18n.format(lang: Lang, key: string, vars: { [string]: string }): string
	local text = I18n.t(lang, key)
	for k, v in pairs(vars) do
		text = string.gsub(text, "{" .. k .. "}", v)
	end
	return text
end

function I18n.name_presets(lang: Lang): { string }
	if lang == "tr" then
		return I18n.NAME_PRESETS_TR
	end
	return I18n.NAME_PRESETS_EN
end

return I18n
