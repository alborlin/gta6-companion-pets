#pragma once
#include <string>

namespace cp {

enum class Lang { Tr, En };

const char* tr(Lang lang, const char* key);
Lang lang_toggle(Lang l);
const char* lang_str(Lang l);
Lang lang_from(const std::string& s);
const char* const* name_presets(Lang lang, size_t* count);

}  // namespace cp
