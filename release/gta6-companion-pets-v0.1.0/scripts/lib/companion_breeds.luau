--!strict
-- Companion Pets breed catalog (v0.1.0)
-- Model names from GTA VI 1.0.2.1 wildlife dumps (GTADB / DurtyFree dumps / SixStarMods guides).
-- hash64 = MurmurHash3_x64_128 low64 (same algorithm as VISE model_hash64 / vise.mm3_64).
-- joaat32 = community-reported Jenkins hashes (guides); spawn uses hash64 via VISE::_CREATE_PED.
-- NOTE: These crm_dog_* / crm_cat_* models are NOT in VISE's built-in 94-animal ped catalog;
-- they come from game-file wildlife lists. Untested in-game — spawn may fail if a model is absent.

export type BreedEntry = {
	id: string,
	species: string, -- "dog" | "cat"
	model: string,
	hash64: string,
	joaat32: string,
	label_en: string,
	label_tr: string,
	sex: string,
}

local Breeds = {}

local DOGS: { BreedEntry } = {
	{ id = "crm_dog_boxer_f_00", species = "dog", model = "crm_dog_boxer_f_00", hash64 = "0x696AD784718503C1", joaat32 = "0xE2FBD35D", label_en = "Boxer", label_tr = "Boxer", sex = "f" },
	{ id = "crm_dog_boxer_m_00", species = "dog", model = "crm_dog_boxer_m_00", hash64 = "0xDD858E36C43748F1", joaat32 = "0xB2B077EE", label_en = "Boxer", label_tr = "Boxer", sex = "m" },
	{ id = "crm_dog_boxerstray_m_00", species = "dog", model = "crm_dog_boxerstray_m_00", hash64 = "0x9957513219147E9C", joaat32 = "0xE589A758", label_en = "Boxer (stray)", label_tr = "Sokak Boxer", sex = "m" },
	{ id = "crm_dog_bulldogfrench_f_00", species = "dog", model = "crm_dog_bulldogfrench_f_00", hash64 = "0x524F727E17D9E3DA", joaat32 = "0x7C48531D", label_en = "French Bulldog", label_tr = "Fransız Bulldog", sex = "f" },
	{ id = "crm_dog_bulldogfrench_m_00", species = "dog", model = "crm_dog_bulldogfrench_m_00", hash64 = "0xC968E5447A26CB76", joaat32 = "0x98440334", label_en = "French Bulldog", label_tr = "Fransız Bulldog", sex = "m" },
	{ id = "crm_dog_bulldogfrenchstray_m_00", species = "dog", model = "crm_dog_bulldogfrenchstray_m_00", hash64 = "0xBF0968D0E726B44C", joaat32 = "0xACD9E086", label_en = "French Bulldog (stray)", label_tr = "Sokak Fransız Bulldog", sex = "m" },
	{ id = "crm_dog_carolina_m_00", species = "dog", model = "crm_dog_carolina_m_00", hash64 = "0xED4418E4994E2A59", joaat32 = "0xE6C5046B", label_en = "Carolina Dog", label_tr = "Carolina Köpeği", sex = "m" },
	{ id = "crm_dog_carolinastray_f_00", species = "dog", model = "crm_dog_carolinastray_f_00", hash64 = "0xF32D888726E0B25E", joaat32 = "0x239CF7CA", label_en = "Carolina Dog (stray)", label_tr = "Sokak Carolina", sex = "f" },
	{ id = "crm_dog_carolinastray_m_00", species = "dog", model = "crm_dog_carolinastray_m_00", hash64 = "0x567E5686EE64E605", joaat32 = "0xDC2D9D5C", label_en = "Carolina Dog (stray)", label_tr = "Sokak Carolina", sex = "m" },
	{ id = "crm_dog_catahoulacur_f_00", species = "dog", model = "crm_dog_catahoulacur_f_00", hash64 = "0x69B3CE595C36A94F", joaat32 = "0x83850F3F", label_en = "Catahoula Cur", label_tr = "Catahoula Cur", sex = "f" },
	{ id = "crm_dog_catahoulacur_m_00", species = "dog", model = "crm_dog_catahoulacur_m_00", hash64 = "0x757D29DD008C9A10", joaat32 = "0x5C3C681F", label_en = "Catahoula Cur", label_tr = "Catahoula Cur", sex = "m" },
	{ id = "crm_dog_catahoulacurstray_m_00", species = "dog", model = "crm_dog_catahoulacurstray_m_00", hash64 = "0xA90728165725A86D", joaat32 = "0x770E10A9", label_en = "Catahoula Cur (stray)", label_tr = "Sokak Catahoula", sex = "m" },
	{ id = "crm_dog_chihuahua_f_00", species = "dog", model = "crm_dog_chihuahua_f_00", hash64 = "0x1FC105F712AC5FFE", joaat32 = "0x3CF0D438", label_en = "Chihuahua", label_tr = "Chihuahua", sex = "f" },
	{ id = "crm_dog_chihuahua_m_00", species = "dog", model = "crm_dog_chihuahua_m_00", hash64 = "0x4CEF56F74A60D46A", joaat32 = "0xD80478AB", label_en = "Chihuahua", label_tr = "Chihuahua", sex = "m" },
	{ id = "crm_dog_chihuahuastray_m_00", species = "dog", model = "crm_dog_chihuahuastray_m_00", hash64 = "0xD0D9D90B4952D157", joaat32 = "0xB3F5C5DB", label_en = "Chihuahua (stray)", label_tr = "Sokak Chihuahua", sex = "m" },
	{ id = "crm_dog_collieborder_f_00", species = "dog", model = "crm_dog_collieborder_f_00", hash64 = "0x4FE7CCDEF490A242", joaat32 = "0xC20A09E5", label_en = "Border Collie", label_tr = "Border Collie", sex = "f" },
	{ id = "crm_dog_collieborder_m_00", species = "dog", model = "crm_dog_collieborder_m_00", hash64 = "0xDBBA7C3D07B76953", joaat32 = "0x27EEABFD", label_en = "Border Collie", label_tr = "Border Collie", sex = "m" },
	{ id = "crm_dog_collieborderstray_m_00", species = "dog", model = "crm_dog_collieborderstray_m_00", hash64 = "0x3F6AC9CC05284F83", joaat32 = "0x2571D63A", label_en = "Border Collie (stray)", label_tr = "Sokak Border Collie", sex = "m" },
	{ id = "crm_dog_foxhoundamerican_f_00", species = "dog", model = "crm_dog_foxhoundamerican_f_00", hash64 = "0x530119CE2C8C2C7B", joaat32 = "0x124BC9C4", label_en = "American Foxhound", label_tr = "Amerikan Foxhound", sex = "f" },
	{ id = "crm_dog_foxhoundamerican_m_00", species = "dog", model = "crm_dog_foxhoundamerican_m_00", hash64 = "0xF214BEDDCCA5D317", joaat32 = "0x0250219E", label_en = "American Foxhound", label_tr = "Amerikan Foxhound", sex = "m" },
	{ id = "crm_dog_malinoisbelgian_f_00", species = "dog", model = "crm_dog_malinoisbelgian_f_00", hash64 = "0xF3928FEB8B3A9E6A", joaat32 = "0x5E0353B9", label_en = "Belgian Malinois", label_tr = "Belçika Malinois", sex = "f" },
	{ id = "crm_dog_malinoisbelgian_m_00", species = "dog", model = "crm_dog_malinoisbelgian_m_00", hash64 = "0x9358E3A84ADD3C63", joaat32 = "0x73B9BBEE", label_en = "Belgian Malinois", label_tr = "Belçika Malinois", sex = "m" },
	{ id = "crm_dog_maltese_f_00", species = "dog", model = "crm_dog_maltese_f_00", hash64 = "0x28AA5A0B4023564A", joaat32 = "0x4BFCB782", label_en = "Maltese", label_tr = "Maltese", sex = "f" },
	{ id = "crm_dog_maltese_m_00", species = "dog", model = "crm_dog_maltese_m_00", hash64 = "0xEB46F3055CFCD3B6", joaat32 = "0xF31717F0", label_en = "Maltese", label_tr = "Maltese", sex = "m" },
	{ id = "crm_dog_pinscherdoberman_f_00", species = "dog", model = "crm_dog_pinscherdoberman_f_00", hash64 = "0x0D218D6D1BC9A48E", joaat32 = "0x6DC9B698", label_en = "Doberman Pinscher", label_tr = "Doberman", sex = "f" },
	{ id = "crm_dog_pinscherdoberman_m_00", species = "dog", model = "crm_dog_pinscherdoberman_m_00", hash64 = "0x72FA12A8666EFEF6", joaat32 = "0x90C0E441", label_en = "Doberman Pinscher", label_tr = "Doberman", sex = "m" },
	{ id = "crm_dog_poodlestandard_f_00", species = "dog", model = "crm_dog_poodlestandard_f_00", hash64 = "0xA09E694941B76EC4", joaat32 = "0xBA38669D", label_en = "Standard Poodle", label_tr = "Standart Poodle", sex = "f" },
	{ id = "crm_dog_poodlestandard_m_00", species = "dog", model = "crm_dog_poodlestandard_m_00", hash64 = "0x86F582C846A9860E", joaat32 = "0x27E31C64", label_en = "Standard Poodle", label_tr = "Standart Poodle", sex = "m" },
	{ id = "crm_dog_retrieverlabrador_m_00", species = "dog", model = "crm_dog_retrieverlabrador_m_00", hash64 = "0x90672F82474E460F", joaat32 = "0x94E8522F", label_en = "Labrador Retriever", label_tr = "Labrador", sex = "m" },
	{ id = "crm_dog_retrieverlabradorstray_f_00", species = "dog", model = "crm_dog_retrieverlabradorstray_f_00", hash64 = "0xAC8542F2AC438A96", joaat32 = "0x7DF5FE75", label_en = "Labrador Retriever (stray)", label_tr = "Sokak Labrador", sex = "f" },
	{ id = "crm_dog_retrieverlabradorstray_m_00", species = "dog", model = "crm_dog_retrieverlabradorstray_m_00", hash64 = "0xC9B1F3598F911CB1", joaat32 = "0xF2880C4D", label_en = "Labrador Retriever (stray)", label_tr = "Sokak Labrador", sex = "m" },
	{ id = "crm_dog_rottweiler_f_00", species = "dog", model = "crm_dog_rottweiler_f_00", hash64 = "0x3B7318464FD78059", joaat32 = "0x31774104", label_en = "Rottweiler", label_tr = "Rottweiler", sex = "f" },
	{ id = "crm_dog_rottweiler_m_00", species = "dog", model = "crm_dog_rottweiler_m_00", hash64 = "0x3CD15BC7AE86F886", joaat32 = "0x2A1448B6", label_en = "Rottweiler", label_tr = "Rottweiler", sex = "m" },
	{ id = "crm_dog_rottweilerstray_m_00", species = "dog", model = "crm_dog_rottweilerstray_m_00", hash64 = "0xD067B5F0EDEAFCCF", joaat32 = "0xC5AE09B2", label_en = "Rottweiler (stray)", label_tr = "Sokak Rottweiler", sex = "m" },
	{ id = "crm_dog_shepherdaustralian_m_00", species = "dog", model = "crm_dog_shepherdaustralian_m_00", hash64 = "0x7B17DF6E9F694C8F", joaat32 = "0xAC9FED4A", label_en = "Australian Shepherd", label_tr = "Avustralya Çoban Köpeği", sex = "m" },
	{ id = "crm_dog_shepherdgerman_f_00", species = "dog", model = "crm_dog_shepherdgerman_f_00", hash64 = "0xCBA22053E601503A", joaat32 = "0x6E3ADAAC", label_en = "German Shepherd", label_tr = "Alman Kurdu", sex = "f" },
	{ id = "crm_dog_shepherdgerman_m_00", species = "dog", model = "crm_dog_shepherdgerman_m_00", hash64 = "0x1CFE14F55D98CE23", joaat32 = "0x2C22622A", label_en = "German Shepherd", label_tr = "Alman Kurdu", sex = "m" },
	{ id = "crm_dog_shepherdgermanstray_m_00", species = "dog", model = "crm_dog_shepherdgermanstray_m_00", hash64 = "0xA4042CEBCB47589E", joaat32 = "0x0D05881A", label_en = "German Shepherd (stray)", label_tr = "Sokak Alman Kurdu", sex = "m" },
	{ id = "crm_dog_terrierbullpitamerican_f_00", species = "dog", model = "crm_dog_terrierbullpitamerican_f_00", hash64 = "0x21C22A21438D2714", joaat32 = "0xEE2925B0", label_en = "American Pit Bull Terrier", label_tr = "Amerikan Pitbull", sex = "f" },
	{ id = "crm_dog_terrierbullpitamerican_m_00", species = "dog", model = "crm_dog_terrierbullpitamerican_m_00", hash64 = "0x93E7B25792C942F7", joaat32 = "0x4D0568F5", label_en = "American Pit Bull Terrier", label_tr = "Amerikan Pitbull", sex = "m" },
	{ id = "crm_dog_terrierbullpitamericanstray_m_00", species = "dog", model = "crm_dog_terrierbullpitamericanstray_m_00", hash64 = "0xE502DFE97EC6494E", joaat32 = "0x127E822E", label_en = "American Pit Bull Terrier (stray)", label_tr = "Sokak Pitbull", sex = "m" },
	{ id = "crm_dog_terrieryorkshire_f_00", species = "dog", model = "crm_dog_terrieryorkshire_f_00", hash64 = "0x8948195E4814E12E", joaat32 = "0xDBBFC372", label_en = "Yorkshire Terrier", label_tr = "Yorkshire Terrier", sex = "f" },
	{ id = "crm_dog_terrieryorkshire_m_00", species = "dog", model = "crm_dog_terrieryorkshire_m_00", hash64 = "0xA4BC403328D25299", joaat32 = "0xB48D9614", label_en = "Yorkshire Terrier", label_tr = "Yorkshire Terrier", sex = "m" },
}

local CATS: { BreedEntry } = {
	{ id = "crm_cat_feral_m_00", species = "cat", model = "crm_cat_feral_m_00", hash64 = "0x9F0F8BC9AA7474B5", joaat32 = "0x3B36D69F", label_en = "Feral Cat", label_tr = "Sokak Kedisi", sex = "m" },
	{ id = "crm_cat_shorthairamerican_m_00", species = "cat", model = "crm_cat_shorthairamerican_m_00", hash64 = "0xE69175F200B551C1", joaat32 = "0x279A137C", label_en = "American Shorthair", label_tr = "Amerikan Shorthair", sex = "m" },
	{ id = "crm_cat_shorthairamerican_m_01", species = "cat", model = "crm_cat_shorthairamerican_m_01", hash64 = "0x1F69DBD597AA4FB2", joaat32 = "0x3D4C3EE0", label_en = "American Shorthair", label_tr = "Amerikan Shorthair", sex = "m" },
}

local ALL: { BreedEntry } = {}
for _, e in ipairs(DOGS) do
	table.insert(ALL, e)
end
for _, e in ipairs(CATS) do
	table.insert(ALL, e)
end

Breeds.DOGS = DOGS
Breeds.CATS = CATS
Breeds.ALL = ALL

function Breeds.find(id: string): BreedEntry?
	for _, e in ipairs(ALL) do
		if e.id == id or e.model == id then
			return e
		end
	end
	return nil
end

function Breeds.default_dog(): BreedEntry
	return DOGS[37] -- German Shepherd male (Chop-like)
end

function Breeds.default_cat(): BreedEntry
	return CATS[2]
end

function Breeds.label(entry: BreedEntry, lang: string): string
	if lang == "tr" then
		return entry.label_tr
	end
	return entry.label_en
end

return Breeds
