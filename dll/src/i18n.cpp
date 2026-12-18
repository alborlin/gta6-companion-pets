#include "cp_i18n.h"

#include <cstring>

namespace cp {

const char* tr(Lang lang, const char* key) {
    struct Row {
        const char* k;
        const char* tr;
        const char* en;
    };
    static const Row rows[] = {
        {"mod_title", "Yoldaş Hayvanlar", "Companion Pets"},
        // Turkish is frozen (2026-12-17): kept, no longer maintained. A new string may carry its English text in the Turkish slot.
        {"mod_ready", "Hazır", "Ready"},
        {"need_invoker", "Invoker hazır değil", "Invoker not ready"},
        {"lang_toggle", "Dil: Türkçe", "Language: English"},
        {"adopt", "Sahiplen / Çağır", "Adopt / Summon"},
        {"dismiss", "Gönder", "Dismiss"},
        {"species_dog", "Köpek", "Dog"},
        {"species_cat", "Kedi", "Cat"},
        {"species_alligator", "Timsah", "Alligator"},
        {"breed", "Irk", "Breed"},
        {"name", "İsim", "Name"},
        {"cmd_follow", "Takip et", "Follow"},
        {"cmd_sit", "Otur / Bekle", "Sit / Stay"},
        {"cmd_come", "Gel", "Come"},
        {"cmd_attack", "Saldır", "Attack"},
        {"cmd_feed", "Besle", "Feed"},
        {"cmd_pet", "Sev", "Pet"},
        {"cmd_carry", "Kucağa al / bırak", "Pick up / put down"},
        {"hunger", "Açlık", "Hunger"},
        {"affection", "Sevgi", "Affection"},
        {"status_following", "Takip ediyor", "Following"},
        {"status_staying", "Bekliyor", "Staying"},
        {"status_coming", "Geliyor", "Coming"},
        {"status_roaming", "Etrafta geziniyor", "Roaming"},
        {"cmd_roam", "Burada gezin", "Roam here"},
        {"status_attacking", "Saldırıyor", "Attacking"},
        {"status_vehicle", "Araçta", "In vehicle"},
        {"status_entering_vehicle", "Araca biniyor…", "Entering vehicle…"},
        {"status_carried", "Kucakta", "Carried"},
        {"status_put_down", "Yere bırakıldı", "Put down"},
        {"status_too_big", "Çok büyük — kucaklanamaz", "Too big to carry"},
        {"status_teleported", "Yanına ışınlandı", "Teleported nearby"},
        {"status_dismissed", "Gönderildi", "Dismissed"},
        {"status_spawning", "Çağrılıyor…", "Spawning…"},
        {"status_wait", "Bekle…", "Please wait"},
        {"status_spawn_fail", "Çağırma başarısız", "Spawn failed"},
        {"status_no_target", "Hedef yok", "No target"},
        {"status_fed", "Beslendi", "Fed"},
        {"status_petted", "Sevildi", "Petted"},
        {"status_obey_slow", "İtaat yavaş", "Slow to obey"},
        {"opt_invincible", "Ölümsüzlük", "Invincibility"},
        {"opt_sniff", "Uyuşturucu ara", "Sniff out drugs"},
        {"opt_boot", "Oyun başlayınca çağır", "Spawn on boot"},
        {"opt_blip", "Harita işareti", "Map blip"},
        {"opt_hud", "HUD göster", "Show HUD"},
        {"look", "Görünüm", "Look"},
        {"opt_hud_pos", "HUD konumu", "HUD position"},
        {"hud_pos_0", "sol üst", "top left"},
        {"hud_pos_1", "üst orta", "top centre"},
        {"hud_pos_2", "sağ üst", "top right"},
        {"hud_pos_3", "sağ alt", "bottom right"},
        {"hud_pos_4", "sol alt", "bottom left"},
        {"hud_pos_5", "mini haritanın yanı", "beside the minimap"},
        {"home_add", "Burası ev: burada gezsin", "Make this a home"},
        {"home_remove", "Burası artık ev değil", "Remove this home"},
        {"home_set", "Ev kaydedildi", "Home saved - the pet roams here by itself"},
        {"home_gone", "Ev silindi", "Home removed"},
        {"opt_vehicle", "Araç yolcusu", "Vehicle passenger"},
        {"opt_attack", "Saldırı komutu", "Attack command"},
        {"help_keys", "F6 menü | Num0 çağır | N1-9 komutlar | dil: menü",
         "F6 menu | Num0 summon | N1-9 commands | language: menu"},
        {"test_spawn_human", "Test: ambient insan pedi", "Test: spawn ambient human"},
        {"untested", "UYARI: Oyunda test edilmedi", "WARNING: Untested in-game"},
        {"hud_hint_f6", "F6 menü", "F6 menu"},
        {"on", "Açık", "On"},
        {"off", "Kapalı", "Off"},
        // HUD chip words. Stored in capitals on purpose: uppercasing in code gets Turkish wrong (i -> İ, ı -> I).
        {"hud_following", "TAKİPTE", "FOLLOWING"},
        {"hud_staying", "BEKLİYOR", "STAYING"},
        {"hud_coming", "GELİYOR", "COMING"},
        {"hud_roaming", "GEZİYOR", "ROAMING"},
        {"hud_attacking", "SALDIRIYOR", "ATTACKING"},
        {"hud_vehicle", "ARAÇTA", "IN VEHICLE"},
        {"hud_entering", "ARACA BİNİYOR", "ENTERING VEHICLE"},
        {"hud_carried", "KUCAKTA", "CARRIED"},
        {"hud_spawning", "ÇAĞRILIYOR…", "SPAWNING…"},
        {"hud_defending", "KORUYOR", "DEFENDING"},
        {"hud_passive", "PASİF", "PASSIVE"},
        {"hud_attacks_off", "SALDIRI KAPALI", "ATTACKS OFF"},
        {"hud_hold", "TUTUŞ", "HOLD"},
        {"hud_lethal", "ÖLDÜRÜCÜ", "LETHAL"},
        {"hud_hurt", "YARALI", "HURT"},
        {"hud_searching", "ARIYOR", "SEARCHING"},
        {"hud_scent", "KOKU ALDI", "ON A SCENT"},
        {"hud_found", "BULDU", "FOUND IT"},
        {"hud_menu_title", "YOLDAŞ HAYVANLAR", "COMPANION PETS"},
    };
    for (auto& r : rows) {
        if (strcmp(r.k, key) == 0) return lang == Lang::Tr ? r.tr : r.en;
    }
    return key;
}

Lang lang_toggle(Lang l) { return l == Lang::Tr ? Lang::En : Lang::Tr; }
const char* lang_str(Lang l) { return l == Lang::Tr ? "tr" : "en"; }
Lang lang_from(const std::string& s) { return s == "en" ? Lang::En : Lang::Tr; }

static const char* kNamesTr[] = {"Chop", "Max", "Pamuk", "Boncuk", "Kara", "Lokum", "Tekir", "Zeytin",
                                 "Mırmır", "Karamel", "Duman", "Fındık", "Pasha", "Luna", "Rex", "Mia"};
static const char* kNamesEn[] = {"Chop", "Max", "Buddy", "Luna", "Shadow", "Daisy", "Rex", "Milo",
                                 "Coco", "Pepper", "Scout", "Nala", "Ace", "Bella", "Rocky", "Willow"};

const char* const* name_presets(Lang lang, size_t* count) {
    if (lang == Lang::Tr) {
        *count = sizeof(kNamesTr) / sizeof(kNamesTr[0]);
        return kNamesTr;
    }
    *count = sizeof(kNamesEn) / sizeof(kNamesEn[0]);
    return kNamesEn;
}

}  // namespace cp
