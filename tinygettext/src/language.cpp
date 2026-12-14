// tinygettext - A gettext replacement that works directly on .po files
// Copyright (c) 2006 Ingo Ruhnke <grumbel@gmail.com>
//
// This software is provided 'as-is', without any express or implied
// warranty. In no event will the authors be held liable for any damages
// arising from the use of this software.
//
// Permission is granted to anyone to use this software for any purpose,
// including commercial applications, and to alter it and redistribute it
// freely, subject to the following restrictions:
//
// 1. The origin of this software must not be misrepresented; you must not
//    claim that you wrote the original software. If you use this software
//    in a product, an acknowledgement in the product documentation would be
//    appreciated but is not required.
// 2. Altered source versions must be plainly marked as such, and must not be
//    misrepresented as being the original software.
// 3. This notice may not be removed or altered from any source distribution.
//
// Modified for fcitx5-lotus: adapted to the project's i18n needs (not the original upstream file).

#include "tinygettext/language.hpp"

#include <cassert>
#include <algorithm>
#include <unordered_map>
#include <vector>

namespace tinygettext {

    struct LanguageSpec {
        /** Language code: "de", "en", ... */
        const char* language;

        /** Country code: "BR", "DE", ..., can be 0 */
        const char* country;

        /** Modifier/Varint: "Latn", "ije", "latin"..., can be 0 */
        const char* modifier;

        /** Language name: "German", "English", "French", ... */
        const char* name;

        /** Language name in the specified language */
        const char* name_localized;
    };

    /** Language Definitions */
    //*{
    // NOLINTBEGIN(modernize-avoid-c-arrays, readability-trailing-comma) sentinel-terminated static table
    static const LanguageSpec languages[] = {
        {.language = "aa", .country = nullptr, .modifier = nullptr, .name = "Afar", .name_localized = "ʿAfár af"},
        {.language = "af", .country = nullptr, .modifier = nullptr, .name = "Afrikaans", .name_localized = "Afrikaans"},
        {.language = "af", .country = "ZA", .modifier = nullptr, .name = "Afrikaans (South Africa)", .name_localized = nullptr},
        {.language = "am", .country = nullptr, .modifier = nullptr, .name = "Amharic", .name_localized = "ኣማርኛ"},
        {.language = "ar", .country = nullptr, .modifier = nullptr, .name = "Arabic", .name_localized = "العربية"},
        {.language = "ar", .country = "AR", .modifier = nullptr, .name = "Arabic (Argentina)", .name_localized = nullptr},
        {.language = "ar", .country = "OM", .modifier = nullptr, .name = "Arabic (Oman)", .name_localized = nullptr},
        {.language = "ar", .country = "SA", .modifier = nullptr, .name = "Arabic (Saudi Arabia)", .name_localized = nullptr},
        {.language = "ar", .country = "SY", .modifier = nullptr, .name = "Arabic (Syrian Arab Republic)", .name_localized = nullptr},
        {.language = "ar", .country = "TN", .modifier = nullptr, .name = "Arabic (Tunisia)", .name_localized = nullptr},
        {.language = "as", .country = nullptr, .modifier = nullptr, .name = "Assamese", .name_localized = "অসমীয়া"},
        {.language = "ast", .country = nullptr, .modifier = nullptr, .name = "Asturian", .name_localized = "Asturianu"},
        {.language = "ay", .country = nullptr, .modifier = nullptr, .name = "Aymara", .name_localized = "aymar aru"},
        {.language = "az", .country = nullptr, .modifier = nullptr, .name = "Azerbaijani", .name_localized = "Azərbaycanca"},
        {.language = "az", .country = "IR", .modifier = nullptr, .name = "Azerbaijani (Iran)", .name_localized = nullptr},
        {.language = "be", .country = nullptr, .modifier = nullptr, .name = "Belarusian", .name_localized = "Беларуская мова"},
        {.language = "be", .country = nullptr, .modifier = "latin", .name = "Belarusian", .name_localized = "Беларуская мова"},
        {.language = "bg", .country = nullptr, .modifier = nullptr, .name = "Bulgarian", .name_localized = "български"},
        {.language = "bg", .country = "BG", .modifier = nullptr, .name = "Bulgarian (Bulgaria)", .name_localized = nullptr},
        {.language = "bn", .country = nullptr, .modifier = nullptr, .name = "Bengali", .name_localized = "বাংলা"},
        {.language = "bn", .country = "BD", .modifier = nullptr, .name = "Bengali (Bangladesh)", .name_localized = nullptr},
        {.language = "bn", .country = "IN", .modifier = nullptr, .name = "Bengali (India)", .name_localized = nullptr},
        {.language = "bo", .country = nullptr, .modifier = nullptr, .name = "Tibetan", .name_localized = "བོད་སྐད་"},
        {.language = "br", .country = nullptr, .modifier = nullptr, .name = "Breton", .name_localized = "brezhoneg"},
        {.language = "bs", .country = nullptr, .modifier = nullptr, .name = "Bosnian", .name_localized = "Bosanski"},
        {.language = "bs", .country = "BA", .modifier = nullptr, .name = "Bosnian (Bosnia/Herzegovina)", .name_localized = nullptr},
        {.language = "bs", .country = "BS", .modifier = nullptr, .name = "Bosnian (Bahamas)", .name_localized = nullptr},
        {.language = "ca", .country = "ES", .modifier = "valencia", .name = "Catalan (valencia)", .name_localized = nullptr},
        {.language = "ca", .country = "ES", .modifier = nullptr, .name = "Catalan (Spain)", .name_localized = nullptr},
        {.language = "ca", .country = nullptr, .modifier = "valencia", .name = "Catalan (valencia)", .name_localized = nullptr},
        {.language = "ca", .country = nullptr, .modifier = nullptr, .name = "Catalan", .name_localized = nullptr},
        {.language = "cmn", .country = nullptr, .modifier = nullptr, .name = "Mandarin", .name_localized = nullptr},
        {.language = "co", .country = nullptr, .modifier = nullptr, .name = "Corsican", .name_localized = "corsu"},
        {.language = "cs", .country = nullptr, .modifier = nullptr, .name = "Czech", .name_localized = "Čeština"},
        {.language = "cs", .country = "CZ", .modifier = nullptr, .name = "Czech (Czech Republic)", .name_localized = "Čeština (Česká Republika)"},
        {.language = "cy", .country = nullptr, .modifier = nullptr, .name = "Welsh", .name_localized = "Welsh"},
        {.language = "cy", .country = "GB", .modifier = nullptr, .name = "Welsh (Great Britain)", .name_localized = "Welsh (Great Britain)"},
        {.language = "cz", .country = nullptr, .modifier = nullptr, .name = "Unknown language", .name_localized = "Unknown language"},
        {.language = "da", .country = nullptr, .modifier = nullptr, .name = "Danish", .name_localized = "Dansk"},
        {.language = "da", .country = "DK", .modifier = nullptr, .name = "Danish (Denmark)", .name_localized = "Dansk (Danmark)"},
        {.language = "de", .country = nullptr, .modifier = nullptr, .name = "German", .name_localized = "Deutsch"},
        {.language = "de", .country = "AT", .modifier = nullptr, .name = "German (Austria)", .name_localized = "Deutsch (Österreich)"},
        {.language = "de", .country = "CH", .modifier = nullptr, .name = "German (Switzerland)", .name_localized = "Deutsch (Schweiz)"},
        {.language = "de", .country = "DE", .modifier = nullptr, .name = "German (Germany)", .name_localized = "Deutsch (Deutschland)"},
        {.language = "dk", .country = nullptr, .modifier = nullptr, .name = "Unknown language", .name_localized = "Unknown language"},
        {.language = "dz", .country = nullptr, .modifier = nullptr, .name = "Dzongkha", .name_localized = "རྫོང་ཁ"},
        {.language = "el", .country = nullptr, .modifier = nullptr, .name = "Greek", .name_localized = "ελληνικά"},
        {.language = "el", .country = "GR", .modifier = nullptr, .name = "Greek (Greece)", .name_localized = nullptr},
        {.language = "en", .country = nullptr, .modifier = nullptr, .name = "English", .name_localized = "English"},
        {.language = "en", .country = "AU", .modifier = nullptr, .name = "English (Australia)", .name_localized = "English (Australia)"},
        {.language = "en", .country = "CA", .modifier = nullptr, .name = "English (Canada)", .name_localized = "English (Canada)"},
        {.language = "en", .country = "GB", .modifier = nullptr, .name = "English (Great Britain)", .name_localized = "English (Great Britain)"},
        {.language = "en", .country = "US", .modifier = nullptr, .name = "English (United States)", .name_localized = "English (United States)"},
        {.language = "en", .country = "ZA", .modifier = nullptr, .name = "English (South Africa)", .name_localized = "English (South Africa)"},
        {.language = "en", .country = nullptr, .modifier = "boldquot", .name = "English", .name_localized = "English"},
        {.language = "en", .country = nullptr, .modifier = "quot", .name = "English", .name_localized = "English"},
        {.language = "en", .country = "US", .modifier = "piglatin", .name = "English", .name_localized = "English"},
        {.language = "eo", .country = nullptr, .modifier = nullptr, .name = "Esperanto", .name_localized = "Esperanto"},
        {.language = "es", .country = nullptr, .modifier = nullptr, .name = "Spanish", .name_localized = "Español"},
        {.language = "es", .country = "AR", .modifier = nullptr, .name = "Spanish (Argentina)", .name_localized = nullptr},
        {.language = "es", .country = "CL", .modifier = nullptr, .name = "Spanish (Chile)", .name_localized = nullptr},
        {.language = "es", .country = "CO", .modifier = nullptr, .name = "Spanish (Colombia)", .name_localized = nullptr},
        {.language = "es", .country = "CR", .modifier = nullptr, .name = "Spanish (Costa Rica)", .name_localized = nullptr},
        {.language = "es", .country = "DO", .modifier = nullptr, .name = "Spanish (Dominican Republic)", .name_localized = nullptr},
        {.language = "es", .country = "EC", .modifier = nullptr, .name = "Spanish (Ecuador)", .name_localized = nullptr},
        {.language = "es", .country = "ES", .modifier = nullptr, .name = "Spanish (Spain)", .name_localized = nullptr},
        {.language = "es", .country = "GT", .modifier = nullptr, .name = "Spanish (Guatemala)", .name_localized = nullptr},
        {.language = "es", .country = "HN", .modifier = nullptr, .name = "Spanish (Honduras)", .name_localized = nullptr},
        {.language = "es", .country = "LA", .modifier = nullptr, .name = "Spanish (Laos)", .name_localized = nullptr},
        {.language = "es", .country = "MX", .modifier = nullptr, .name = "Spanish (Mexico)", .name_localized = nullptr},
        {.language = "es", .country = "NI", .modifier = nullptr, .name = "Spanish (Nicaragua)", .name_localized = nullptr},
        {.language = "es", .country = "PA", .modifier = nullptr, .name = "Spanish (Panama)", .name_localized = nullptr},
        {.language = "es", .country = "PE", .modifier = nullptr, .name = "Spanish (Peru)", .name_localized = nullptr},
        {.language = "es", .country = "PR", .modifier = nullptr, .name = "Spanish (Puerto Rico)", .name_localized = nullptr},
        {.language = "es", .country = "SV", .modifier = nullptr, .name = "Spanish (El Salvador)", .name_localized = nullptr},
        {.language = "es", .country = "UY", .modifier = nullptr, .name = "Spanish (Uruguay)", .name_localized = nullptr},
        {.language = "es", .country = "VE", .modifier = nullptr, .name = "Spanish (Venezuela)", .name_localized = nullptr},
        {.language = "et", .country = nullptr, .modifier = nullptr, .name = "Estonian", .name_localized = "eesti keel"},
        {.language = "et", .country = "EE", .modifier = nullptr, .name = "Estonian (Estonia)", .name_localized = nullptr},
        {.language = "et", .country = "ET", .modifier = nullptr, .name = "Estonian (Ethiopia)", .name_localized = nullptr},
        {.language = "eu", .country = nullptr, .modifier = nullptr, .name = "Basque", .name_localized = "euskara"},
        {.language = "eu", .country = "ES", .modifier = nullptr, .name = "Basque (Spain)", .name_localized = nullptr},
        {.language = "fa", .country = nullptr, .modifier = nullptr, .name = "Persian", .name_localized = "فارسى"},
        {.language = "fa", .country = "AF", .modifier = nullptr, .name = "Persian (Afghanistan)", .name_localized = nullptr},
        {.language = "fa", .country = "IR", .modifier = nullptr, .name = "Persian (Iran)", .name_localized = nullptr},
        {.language = "fi", .country = nullptr, .modifier = nullptr, .name = "Finnish", .name_localized = "suomi"},
        {.language = "fi", .country = "FI", .modifier = nullptr, .name = "Finnish (Finland)", .name_localized = nullptr},
        {.language = "fo", .country = nullptr, .modifier = nullptr, .name = "Faroese", .name_localized = "Føroyskt"},
        {.language = "fo", .country = "FO", .modifier = nullptr, .name = "Faeroese (Faroe Islands)", .name_localized = nullptr},
        {.language = "fr", .country = nullptr, .modifier = nullptr, .name = "French", .name_localized = "Français"},
        {.language = "fr", .country = "CA", .modifier = nullptr, .name = "French (Canada)", .name_localized = "Français (Canada)"},
        {.language = "fr", .country = "CH", .modifier = nullptr, .name = "French (Switzerland)", .name_localized = "Français (Suisse)"},
        {.language = "fr", .country = "FR", .modifier = nullptr, .name = "French (France)", .name_localized = "Français (France)"},
        {.language = "fr", .country = "LU", .modifier = nullptr, .name = "French (Luxembourg)", .name_localized = "Français (Luxembourg)"},
        {.language = "fy", .country = nullptr, .modifier = nullptr, .name = "Frisian", .name_localized = "Frysk"},
        {.language = "ga", .country = nullptr, .modifier = nullptr, .name = "Irish", .name_localized = "Gaeilge"},
        {.language = "gd", .country = nullptr, .modifier = nullptr, .name = "Gaelic Scots", .name_localized = "Gàidhlig"},
        {.language = "gl", .country = nullptr, .modifier = nullptr, .name = "Galician", .name_localized = "Galego"},
        {.language = "gl", .country = "ES", .modifier = nullptr, .name = "Galician (Spain)", .name_localized = nullptr},
        {.language = "gn", .country = nullptr, .modifier = nullptr, .name = "Guarani", .name_localized = "Avañe'ẽ"},
        {.language = "gu", .country = nullptr, .modifier = nullptr, .name = "Gujarati", .name_localized = "ગુજરાતી"},
        {.language = "gv", .country = nullptr, .modifier = nullptr, .name = "Manx", .name_localized = "Gaelg"},
        {.language = "ha", .country = nullptr, .modifier = nullptr, .name = "Hausa", .name_localized = "حَوْسَ"},
        {.language = "he", .country = nullptr, .modifier = nullptr, .name = "Hebrew", .name_localized = "עברית"},
        {.language = "he", .country = "IL", .modifier = nullptr, .name = "Hebrew (Israel)", .name_localized = nullptr},
        {.language = "hi", .country = nullptr, .modifier = nullptr, .name = "Hindi", .name_localized = "हिन्दी"},
        {.language = "hi", .country = "IN", .modifier = nullptr, .name = "Hindi (India)", .name_localized = nullptr},
        {.language = "hr", .country = nullptr, .modifier = nullptr, .name = "Croatian", .name_localized = "Hrvatski"},
        {.language = "hr", .country = "HR", .modifier = nullptr, .name = "Croatian (Croatia)", .name_localized = nullptr},
        {.language = "hu", .country = nullptr, .modifier = nullptr, .name = "Hungarian", .name_localized = "magyar"},
        {.language = "hu", .country = "HU", .modifier = nullptr, .name = "Hungarian (Hungary)", .name_localized = nullptr},
        {.language = "hy", .country = nullptr, .modifier = nullptr, .name = "Armenian", .name_localized = "Հայերեն"},
        {.language = "ia", .country = nullptr, .modifier = nullptr, .name = "Interlingua", .name_localized = "Interlingua"},
        {.language = "id", .country = nullptr, .modifier = nullptr, .name = "Indonesian", .name_localized = "Bahasa Indonesia"},
        {.language = "id", .country = "ID", .modifier = nullptr, .name = "Indonesian (Indonesia)", .name_localized = nullptr},
        {.language = "is", .country = nullptr, .modifier = nullptr, .name = "Icelandic", .name_localized = "Íslenska"},
        {.language = "is", .country = "IS", .modifier = nullptr, .name = "Icelandic (Iceland)", .name_localized = nullptr},
        {.language = "it", .country = nullptr, .modifier = nullptr, .name = "Italian", .name_localized = "Italiano"},
        {.language = "it", .country = "CH", .modifier = nullptr, .name = "Italian (Switzerland)", .name_localized = nullptr},
        {.language = "it", .country = "IT", .modifier = nullptr, .name = "Italian (Italy)", .name_localized = nullptr},
        {.language = "iu", .country = nullptr, .modifier = nullptr, .name = "Inuktitut", .name_localized = "ᐃᓄᒃᑎᑐᑦ/inuktitut"},
        {.language = "ja", .country = nullptr, .modifier = nullptr, .name = "Japanese", .name_localized = "日本語"},
        {.language = "ja", .country = "JP", .modifier = nullptr, .name = "Japanese (Japan)", .name_localized = nullptr},
        {.language = "ka", .country = nullptr, .modifier = nullptr, .name = "Georgian", .name_localized = "ქართული"},
        {.language = "kk", .country = nullptr, .modifier = nullptr, .name = "Kazakh", .name_localized = "Қазақша"},
        {.language = "kl", .country = nullptr, .modifier = nullptr, .name = "Kalaallisut", .name_localized = "Kalaallisut"},
        {.language = "km", .country = nullptr, .modifier = nullptr, .name = "Khmer", .name_localized = "ភាសាខ្មែរ"},
        {.language = "km", .country = "KH", .modifier = nullptr, .name = "Khmer (Cambodia)", .name_localized = nullptr},
        {.language = "kn", .country = nullptr, .modifier = nullptr, .name = "Kannada", .name_localized = "ಕನ್ನಡ"},
        {.language = "ko", .country = nullptr, .modifier = nullptr, .name = "Korean", .name_localized = "한국어"},
        {.language = "ko", .country = "KR", .modifier = nullptr, .name = "Korean (Korea)", .name_localized = nullptr},
        {.language = "ku", .country = nullptr, .modifier = nullptr, .name = "Kurdish", .name_localized = "Kurdî"},
        {.language = "kw", .country = nullptr, .modifier = nullptr, .name = "Cornish", .name_localized = "Kernowek"},
        {.language = "ky", .country = nullptr, .modifier = nullptr, .name = "Kirghiz", .name_localized = nullptr},
        {.language = "la", .country = nullptr, .modifier = nullptr, .name = "Latin", .name_localized = "Latina"},
        {.language = "lo", .country = nullptr, .modifier = nullptr, .name = "Lao", .name_localized = "ລາວ"},
        {.language = "lt", .country = nullptr, .modifier = nullptr, .name = "Lithuanian", .name_localized = "Lietuvių"},
        {.language = "lt", .country = "LT", .modifier = nullptr, .name = "Lithuanian (Lithuania)", .name_localized = nullptr},
        {.language = "lv", .country = nullptr, .modifier = nullptr, .name = "Latvian", .name_localized = "Latviešu"},
        {.language = "lv", .country = "LV", .modifier = nullptr, .name = "Latvian (Latvia)", .name_localized = nullptr},
        {.language = "jbo", .country = nullptr, .modifier = nullptr, .name = "Lojban", .name_localized = "La .lojban."},
        {.language = "mg", .country = nullptr, .modifier = nullptr, .name = "Malagasy", .name_localized = "Malagasy"},
        {.language = "mi", .country = nullptr, .modifier = nullptr, .name = "Maori", .name_localized = "Māori"},
        {.language = "mk", .country = nullptr, .modifier = nullptr, .name = "Macedonian", .name_localized = "Македонски"},
        {.language = "mk", .country = "MK", .modifier = nullptr, .name = "Macedonian (Macedonia)", .name_localized = nullptr},
        {.language = "ml", .country = nullptr, .modifier = nullptr, .name = "Malayalam", .name_localized = "മലയാളം"},
        {.language = "mn", .country = nullptr, .modifier = nullptr, .name = "Mongolian", .name_localized = "Монгол"},
        {.language = "mr", .country = nullptr, .modifier = nullptr, .name = "Marathi", .name_localized = "मराठी"},
        {.language = "ms", .country = nullptr, .modifier = nullptr, .name = "Malay", .name_localized = "Bahasa Melayu"},
        {.language = "ms", .country = "MY", .modifier = nullptr, .name = "Malay (Malaysia)", .name_localized = nullptr},
        {.language = "mt", .country = nullptr, .modifier = nullptr, .name = "Maltese", .name_localized = "Malti"},
        {.language = "my", .country = nullptr, .modifier = nullptr, .name = "Burmese", .name_localized = "မြန်မာဘာသာ"},
        {.language = "my", .country = "MM", .modifier = nullptr, .name = "Burmese (Myanmar)", .name_localized = nullptr},
        {.language = "nb", .country = nullptr, .modifier = nullptr, .name = "Norwegian Bokmal", .name_localized = nullptr},
        {.language = "nb", .country = "NO", .modifier = nullptr, .name = "Norwegian Bokmål (Norway)", .name_localized = nullptr},
        {.language = "nds", .country = nullptr, .modifier = nullptr, .name = "Low German", .name_localized = nullptr},
        {.language = "ne", .country = nullptr, .modifier = nullptr, .name = "Nepali", .name_localized = nullptr},
        {.language = "nl", .country = nullptr, .modifier = nullptr, .name = "Dutch", .name_localized = "Nederlands"},
        {.language = "nl", .country = "BE", .modifier = nullptr, .name = "Dutch (Belgium)", .name_localized = nullptr},
        {.language = "nl", .country = "NL", .modifier = nullptr, .name = "Dutch (Netherlands)", .name_localized = nullptr},
        {.language = "nn", .country = nullptr, .modifier = nullptr, .name = "Norwegian Nynorsk", .name_localized = "Norsk nynorsk"},
        {.language = "nn", .country = "NO", .modifier = nullptr, .name = "Norwegian Nynorsk (Norway)", .name_localized = nullptr},
        {.language = "no", .country = nullptr, .modifier = nullptr, .name = "Norwegian", .name_localized = "Norsk bokmål"},
        {.language = "no", .country = "NO", .modifier = nullptr, .name = "Norwegian (Norway)", .name_localized = nullptr},
        {.language = "no", .country = "NY", .modifier = nullptr, .name = "Norwegian (NY)", .name_localized = nullptr},
        {.language = "nr", .country = nullptr, .modifier = nullptr, .name = "Ndebele, South", .name_localized = nullptr},
        {.language = "oc", .country = nullptr, .modifier = nullptr, .name = "Occitan post 1500", .name_localized = "Occitan"},
        {.language = "om", .country = nullptr, .modifier = nullptr, .name = "Oromo", .name_localized = "Oromoo"},
        {.language = "or", .country = nullptr, .modifier = nullptr, .name = "Oriya", .name_localized = "ଓଡ଼ିଆ"},
        {.language = "pa", .country = nullptr, .modifier = nullptr, .name = "Punjabi", .name_localized = "ਪੰਜਾਬੀ"},
        {.language = "pl", .country = nullptr, .modifier = nullptr, .name = "Polish", .name_localized = "Polski"},
        {.language = "pl", .country = "PL", .modifier = nullptr, .name = "Polish (Poland)", .name_localized = nullptr},
        {.language = "ps", .country = nullptr, .modifier = nullptr, .name = "Pashto", .name_localized = "پښتو"},
        {.language = "pt", .country = nullptr, .modifier = nullptr, .name = "Portuguese", .name_localized = "Português"},
        {.language = "pt", .country = "BR", .modifier = nullptr, .name = "Portuguese (Brazil)", .name_localized = nullptr},
        {.language = "pt", .country = "PT", .modifier = nullptr, .name = "Portuguese (Portugal)", .name_localized = nullptr},
        {.language = "qu", .country = nullptr, .modifier = nullptr, .name = "Quechua", .name_localized = "Runa Simi"},
        {.language = "rm", .country = nullptr, .modifier = nullptr, .name = "Rhaeto-Romance", .name_localized = "Rumantsch"},
        {.language = "ro", .country = nullptr, .modifier = nullptr, .name = "Romanian", .name_localized = "Română"},
        {.language = "ro", .country = "RO", .modifier = nullptr, .name = "Romanian (Romania)", .name_localized = nullptr},
        {.language = "ru", .country = nullptr, .modifier = nullptr, .name = "Russian", .name_localized = "Русский"},
        {.language = "ru", .country = "RU", .modifier = nullptr, .name = "Russian (Russia", .name_localized = nullptr},
        {.language = "rw", .country = nullptr, .modifier = nullptr, .name = "Kinyarwanda", .name_localized = "Kinyarwanda"},
        {.language = "sa", .country = nullptr, .modifier = nullptr, .name = "Sanskrit", .name_localized = nullptr},
        {.language = "sd", .country = nullptr, .modifier = nullptr, .name = "Sindhi", .name_localized = nullptr},
        {.language = "se", .country = nullptr, .modifier = nullptr, .name = "Sami", .name_localized = "Sámegiella"},
        {.language = "se", .country = "NO", .modifier = nullptr, .name = "Sami (Norway)", .name_localized = nullptr},
        {.language = "si", .country = nullptr, .modifier = nullptr, .name = "Sinhalese", .name_localized = nullptr},
        {.language = "sk", .country = nullptr, .modifier = nullptr, .name = "Slovak", .name_localized = "Slovenčina"},
        {.language = "sk", .country = "SK", .modifier = nullptr, .name = "Slovak (Slovakia)", .name_localized = nullptr},
        {.language = "sl", .country = nullptr, .modifier = nullptr, .name = "Slovenian", .name_localized = "Slovenščina"},
        {.language = "sl", .country = "SI", .modifier = nullptr, .name = "Slovenian (Slovenia)", .name_localized = nullptr},
        {.language = "sl", .country = "SL", .modifier = nullptr, .name = "Slovenian (Sierra Leone)", .name_localized = nullptr},
        {.language = "sm", .country = nullptr, .modifier = nullptr, .name = "Samoan", .name_localized = nullptr},
        {.language = "so", .country = nullptr, .modifier = nullptr, .name = "Somali", .name_localized = nullptr},
        {.language = "sp", .country = nullptr, .modifier = nullptr, .name = "Unknown language", .name_localized = nullptr},
        {.language = "sq", .country = nullptr, .modifier = nullptr, .name = "Albanian", .name_localized = "Shqip"},
        {.language = "sq", .country = "AL", .modifier = nullptr, .name = "Albanian (Albania)", .name_localized = nullptr},
        {.language = "sr", .country = nullptr, .modifier = nullptr, .name = "Serbian", .name_localized = "Српски / srpski"},
        {.language = "sr", .country = "YU", .modifier = nullptr, .name = "Serbian (Yugoslavia)", .name_localized = nullptr},
        {.language = "sr", .country = nullptr, .modifier = "ije", .name = "Serbian", .name_localized = nullptr},
        {.language = "sr", .country = nullptr, .modifier = "latin", .name = "Serbian", .name_localized = nullptr},
        {.language = "sr", .country = nullptr, .modifier = "Latn", .name = "Serbian", .name_localized = nullptr},
        {.language = "ss", .country = nullptr, .modifier = nullptr, .name = "Swati", .name_localized = nullptr},
        {.language = "st", .country = nullptr, .modifier = nullptr, .name = "Sotho", .name_localized = nullptr},
        {.language = "sv", .country = nullptr, .modifier = nullptr, .name = "Swedish", .name_localized = "Svenska"},
        {.language = "sv", .country = "SE", .modifier = nullptr, .name = "Swedish (Sweden)", .name_localized = nullptr},
        {.language = "sv", .country = "SV", .modifier = nullptr, .name = "Swedish (El Salvador)", .name_localized = nullptr},
        {.language = "sw", .country = nullptr, .modifier = nullptr, .name = "Swahili", .name_localized = nullptr},
        {.language = "ta", .country = nullptr, .modifier = nullptr, .name = "Tamil", .name_localized = nullptr},
        {.language = "te", .country = nullptr, .modifier = nullptr, .name = "Telugu", .name_localized = nullptr},
        {.language = "tg", .country = nullptr, .modifier = nullptr, .name = "Tajik", .name_localized = nullptr},
        {.language = "th", .country = nullptr, .modifier = nullptr, .name = "Thai", .name_localized = "ไทย"},
        {.language = "th", .country = "TH", .modifier = nullptr, .name = "Thai (Thailand)", .name_localized = nullptr},
        {.language = "ti", .country = nullptr, .modifier = nullptr, .name = "Tigrinya", .name_localized = nullptr},
        {.language = "tk", .country = nullptr, .modifier = nullptr, .name = "Turkmen", .name_localized = nullptr},
        {.language = "tl", .country = nullptr, .modifier = nullptr, .name = "Tagalog", .name_localized = nullptr},
        {.language = "to", .country = nullptr, .modifier = nullptr, .name = "Tonga", .name_localized = nullptr},
        {.language = "tr", .country = nullptr, .modifier = nullptr, .name = "Turkish", .name_localized = "Türkçe"},
        {.language = "tr", .country = "TR", .modifier = nullptr, .name = "Turkish (Turkey)", .name_localized = nullptr},
        {.language = "ts", .country = nullptr, .modifier = nullptr, .name = "Tsonga", .name_localized = nullptr},
        {.language = "tt", .country = nullptr, .modifier = nullptr, .name = "Tatar", .name_localized = nullptr},
        {.language = "ug", .country = nullptr, .modifier = nullptr, .name = "Uighur", .name_localized = nullptr},
        {.language = "uk", .country = nullptr, .modifier = nullptr, .name = "Ukrainian", .name_localized = "Українська"},
        {.language = "uk", .country = "UA", .modifier = nullptr, .name = "Ukrainian (Ukraine)", .name_localized = nullptr},
        {.language = "ur", .country = nullptr, .modifier = nullptr, .name = "Urdu", .name_localized = nullptr},
        {.language = "ur", .country = "PK", .modifier = nullptr, .name = "Urdu (Pakistan)", .name_localized = nullptr},
        {.language = "uz", .country = nullptr, .modifier = nullptr, .name = "Uzbek", .name_localized = nullptr},
        {.language = "uz", .country = nullptr, .modifier = "cyrillic", .name = "Uzbek", .name_localized = nullptr},
        {.language = "vi", .country = nullptr, .modifier = nullptr, .name = "Vietnamese", .name_localized = "Tiếng Việt"},
        {.language = "vi", .country = "VN", .modifier = nullptr, .name = "Vietnamese (Vietnam)", .name_localized = nullptr},
        {.language = "wa", .country = nullptr, .modifier = nullptr, .name = "Walloon", .name_localized = nullptr},
        {.language = "wo", .country = nullptr, .modifier = nullptr, .name = "Wolof", .name_localized = nullptr},
        {.language = "xh", .country = nullptr, .modifier = nullptr, .name = "Xhosa", .name_localized = nullptr},
        {.language = "yi", .country = nullptr, .modifier = nullptr, .name = "Yiddish", .name_localized = "ייִדיש"},
        {.language = "yo", .country = nullptr, .modifier = nullptr, .name = "Yoruba", .name_localized = nullptr},
        {.language = "zh", .country = nullptr, .modifier = nullptr, .name = "Chinese", .name_localized = "中文"},
        {.language = "zh", .country = "CN", .modifier = nullptr, .name = "Chinese (simplified)", .name_localized = "中文 (简体)"},
        {.language = "zh", .country = "HK", .modifier = nullptr, .name = "Chinese (Hong Kong)", .name_localized = "中文 (香港)"},
        {.language = "zh", .country = "TW", .modifier = nullptr, .name = "Chinese (traditional)", .name_localized = "中文 (繁體)"},
        {.language = "zu", .country = nullptr, .modifier = nullptr, .name = "Zulu", .name_localized = nullptr},
        {.language = nullptr, .country = nullptr, .modifier = nullptr, .name = nullptr, .name_localized = nullptr},
    };
    // NOLINTEND(modernize-avoid-c-arrays, readability-trailing-comma)
    //*}

    namespace {

        std::string resolve_language_alias(const std::string& name) {
            using Aliases = std::unordered_map<std::string, std::string>;
            static Aliases language_aliases;
            if (language_aliases.empty()) {
                // FIXME: Many of those are not useful for us, since we leave
                // encoding to the app, not to the language, we could/should
                // also match against all language names, not just aliases from
                // locale.alias

                // Aliases taken from /etc/locale.alias
                language_aliases["bokmal"]           = "nb_NO.ISO-8859-1";
                language_aliases["bokmål"]           = "nb_NO.ISO-8859-1";
                language_aliases["catalan"]          = "ca_ES.ISO-8859-1";
                language_aliases["croatian"]         = "hr_HR.ISO-8859-2";
                language_aliases["czech"]            = "cs_CZ.ISO-8859-2";
                language_aliases["danish"]           = "da_DK.ISO-8859-1";
                language_aliases["dansk"]            = "da_DK.ISO-8859-1";
                language_aliases["deutsch"]          = "de_DE.ISO-8859-1";
                language_aliases["dutch"]            = "nl_NL.ISO-8859-1";
                language_aliases["eesti"]            = "et_EE.ISO-8859-1";
                language_aliases["estonian"]         = "et_EE.ISO-8859-1";
                language_aliases["finnish"]          = "fi_FI.ISO-8859-1";
                language_aliases["français"]         = "fr_FR.ISO-8859-1";
                language_aliases["french"]           = "fr_FR.ISO-8859-1";
                language_aliases["galego"]           = "gl_ES.ISO-8859-1";
                language_aliases["galician"]         = "gl_ES.ISO-8859-1";
                language_aliases["german"]           = "de_DE.ISO-8859-1";
                language_aliases["greek"]            = "el_GR.ISO-8859-7";
                language_aliases["hebrew"]           = "he_IL.ISO-8859-8";
                language_aliases["hrvatski"]         = "hr_HR.ISO-8859-2";
                language_aliases["hungarian"]        = "hu_HU.ISO-8859-2";
                language_aliases["icelandic"]        = "is_IS.ISO-8859-1";
                language_aliases["italian"]          = "it_IT.ISO-8859-1";
                language_aliases["japanese"]         = "ja_JP.eucJP";
                language_aliases["japanese.euc"]     = "ja_JP.eucJP";
                language_aliases["ja_JP"]            = "ja_JP.eucJP";
                language_aliases["ja_JP.ujis"]       = "ja_JP.eucJP";
                language_aliases["japanese.sjis"]    = "ja_JP.SJIS";
                language_aliases["korean"]           = "ko_KR.eucKR";
                language_aliases["korean.euc"]       = "ko_KR.eucKR";
                language_aliases["ko_KR"]            = "ko_KR.eucKR";
                language_aliases["lithuanian"]       = "lt_LT.ISO-8859-13";
                language_aliases["no_NO"]            = "nb_NO.ISO-8859-1";
                language_aliases["no_NO.ISO-8859-1"] = "nb_NO.ISO-8859-1";
                language_aliases["norwegian"]        = "nb_NO.ISO-8859-1";
                language_aliases["nynorsk"]          = "nn_NO.ISO-8859-1";
                language_aliases["polish"]           = "pl_PL.ISO-8859-2";
                language_aliases["portuguese"]       = "pt_PT.ISO-8859-1";
                language_aliases["romanian"]         = "ro_RO.ISO-8859-2";
                language_aliases["russian"]          = "ru_RU.ISO-8859-5";
                language_aliases["slovak"]           = "sk_SK.ISO-8859-2";
                language_aliases["slovene"]          = "sl_SI.ISO-8859-2";
                language_aliases["slovenian"]        = "sl_SI.ISO-8859-2";
                language_aliases["spanish"]          = "es_ES.ISO-8859-1";
                language_aliases["swedish"]          = "sv_SE.ISO-8859-1";
                language_aliases["thai"]             = "th_TH.TIS-620";
                language_aliases["turkish"]          = "tr_TR.ISO-8859-9";
            }

            std::string name_lowercase;
            name_lowercase.resize(name.size());
            for (std::string::size_type i = 0; i < name.size(); ++i)
                name_lowercase[i] = static_cast<char>(tolower(name[i]));

            auto i = language_aliases.find(name_lowercase);
            if (i != language_aliases.end()) {
                return i->second;
            }
            return name;
        }

    } // namespace

    Language Language::from_spec(const std::string& language, const std::string& country, const std::string& modifier) {
        using LanguageSpecMap = std::unordered_map<std::string, std::vector<const LanguageSpec*> >;
        static LanguageSpecMap language_map;

        if (language_map.empty()) {                                           // Init language_map
            for (int i = 0; languages[i].language != nullptr; ++i) {          // NOLINT(cppcoreguidelines-pro-bounds-constant-array-index) sentinel-terminated table
                language_map[languages[i].language].push_back(&languages[i]); // NOLINT(cppcoreguidelines-pro-bounds-constant-array-index)
            }
        }

        auto i = language_map.find(language);
        if (i != language_map.end()) {
            std::vector<const LanguageSpec*>& lst = i->second;

            LanguageSpec                      tmpspec{};
            tmpspec.language = language.c_str();
            tmpspec.country  = country.c_str();
            tmpspec.modifier = modifier.c_str();
            Language            tmplang(&tmpspec);

            const LanguageSpec* best_match       = nullptr;
            int                 best_match_score = 0;
            for (auto& j : lst) { // Search for the language that best matches the given spec, value country more then modifier
                int score = Language::match(Language(j), tmplang);

                if (score > best_match_score) {
                    best_match       = j;
                    best_match_score = score;
                }
            }
            assert(best_match);
            return Language(best_match);
        }
        return {};
    }

    Language Language::from_name(const std::string& spec_str) {
        return from_env(resolve_language_alias(spec_str));
    }

    Language Language::from_env(const std::string& env) {
        // Split LANGUAGE_COUNTRY.CODESET@MODIFIER into parts
        std::string::size_type ln = env.find('_');
        std::string::size_type dt = env.find('.');
        std::string::size_type at = env.find('@');

        std::string            language;
        std::string            country;
        std::string            codeset;
        std::string            modifier;

        //std::cout << ln << " " << dt << " " << at << std::endl;

        language = env.substr(0, std::min({ln, dt, at}));

        if (ln != std::string::npos && ln + 1 < env.size()) // _
        {
            country = env.substr(ln + 1, (std::min(dt, at) == std::string::npos) ? std::string::npos : std::min(dt, at) - (ln + 1));
        }

        if (dt != std::string::npos && dt + 1 < env.size()) // .
        {
            codeset = env.substr(dt + 1, (at == std::string::npos) ? std::string::npos : (at - (dt + 1)));
        }

        if (at != std::string::npos && at + 1 < env.size()) // @
        {
            modifier = env.substr(at + 1);
        }

        return from_spec(language, country, modifier);
    }

    Language::Language(const LanguageSpec* language_spec_) : language_spec(language_spec_) {}

    Language::Language() : language_spec() {}

    int Language::match(const Language& lhs, const Language& rhs) {
        if (lhs.get_language() != rhs.get_language()) {
            return 0;
        }
        // NOLINTBEGIN(modernize-avoid-c-arrays, readability-trailing-comma) fixed 3x3 lookup
        static int match_tbl[3][3] = {
            // modifier match, wildcard, miss
            {9, 8, 5}, // country match
            {7, 6, 3}, // country wildcard
            {4, 2, 1}, // country miss
        };
        // NOLINTEND(modernize-avoid-c-arrays, readability-trailing-comma)

        int c = 0;
        if (lhs.get_country() == rhs.get_country()) {
            c = 0;
        } else if (lhs.get_country().empty() || rhs.get_country().empty()) {
            c = 1;
        } else {
            c = 2;
        }

        int m = 0;
        if (lhs.get_modifier() == rhs.get_modifier()) {
            m = 0;
        } else if (lhs.get_modifier().empty() || rhs.get_modifier().empty()) {
            m = 1;
        } else {
            m = 2;
        }

        return match_tbl[c][m]; // NOLINT(cppcoreguidelines-pro-bounds-constant-array-index)
    }

    std::string Language::get_language() const {
        if (language_spec != nullptr) {
            return language_spec->language;
        }
        return "";
    }

    std::string Language::get_country() const {
        if ((language_spec != nullptr) && (language_spec->country != nullptr)) {
            return language_spec->country;
        }
        return "";
    }

    std::string Language::get_modifier() const {
        if ((language_spec != nullptr) && (language_spec->modifier != nullptr)) {
            return language_spec->modifier;
        }
        return "";
    }

    std::string Language::get_name() const {
        if (language_spec != nullptr) {
            return language_spec->name;
        }
        return "";
    }

    std::string Language::get_localized_name() const {
        if ((language_spec != nullptr) && (language_spec->name_localized != nullptr)) {
            return language_spec->name_localized;
        }
        return this->get_name();
    }

    std::string Language::str() const {
        if (language_spec != nullptr) {
            std::string var;
            var += language_spec->language;
            if (language_spec->country != nullptr) {
                var += '_';
                var += language_spec->country;
            }

            if (language_spec->modifier != nullptr) {
                var += '@';
                var += language_spec->modifier;
            }
            return var;
        }
        return "";
    }

    bool Language::operator==(const Language& rhs) const {
        return language_spec == rhs.language_spec;
    }

    bool Language::operator!=(const Language& rhs) const {
        return language_spec != rhs.language_spec;
    }

} // namespace tinygettext

/* EOF */
