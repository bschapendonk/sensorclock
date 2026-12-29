/**
 * @file The list of time zones and their rules.
 */
'use strict';

// The rules of each time zone in POSIX format, with the names of the zones that use them.
// Source: the IANA time zone database, version 2026f. America/Nuuk and
// America/Scoresbysund are not in the list, because the firmware cannot use their rules.
const ZONE_RULES = {
  '\u003c+00>0': 'Africa/Casablanca Africa/El_Aaiun',
  '\u003c+00>0\u003c+02>-2,M3.5.0/1,M10.5.0/3': 'Antarctica/Troll',
  '\u003c+0330>-3:30': 'Asia/Tehran',
  '\u003c+03>-3':
    'Antarctica/Syowa Asia/Aden Asia/Amman Asia/Baghdad Asia/Bahrain Asia/Damascus Asia/Kuwait Asia/Qatar Asia/Riyadh Europe/Istanbul Europe/Minsk',
  '\u003c+0430>-4:30': 'Asia/Kabul',
  '\u003c+04>-4':
    'Asia/Baku Asia/Dubai Asia/Muscat Asia/Tbilisi Asia/Yerevan Europe/Astrakhan Europe/Samara Europe/Saratov Europe/Ulyanovsk Indian/Mahe Indian/Mauritius Indian/Reunion',
  '\u003c+0530>-5:30': 'Asia/Colombo',
  '\u003c+0545>-5:45': 'Asia/Kathmandu',
  '\u003c+05>-5':
    'Antarctica/Mawson Antarctica/Vostok Asia/Almaty Asia/Aqtau Asia/Aqtobe Asia/Ashgabat Asia/Atyrau Asia/Dushanbe Asia/Oral Asia/Qostanay Asia/Qyzylorda Asia/Samarkand Asia/Tashkent Asia/Yekaterinburg Indian/Kerguelen Indian/Maldives',
  '\u003c+0630>-6:30': 'Asia/Yangon Indian/Cocos',
  '\u003c+06>-6': 'Asia/Bishkek Asia/Dhaka Asia/Omsk Asia/Thimphu Asia/Urumqi Indian/Chagos',
  '\u003c+07>-7':
    'Antarctica/Davis Asia/Bangkok Asia/Barnaul Asia/Ho_Chi_Minh Asia/Hovd Asia/Krasnoyarsk Asia/Novokuznetsk Asia/Novosibirsk Asia/Phnom_Penh Asia/Tomsk Asia/Vientiane Indian/Christmas',
  '\u003c+0845>-8:45': 'Australia/Eucla',
  '\u003c+08>-8':
    'Antarctica/Casey Asia/Brunei Asia/Irkutsk Asia/Kuala_Lumpur Asia/Kuching Asia/Singapore Asia/Ulaanbaatar',
  '\u003c+09>-9': 'Asia/Chita Asia/Dili Asia/Khandyga Asia/Yakutsk Pacific/Palau',
  '\u003c+1030>-10:30\u003c+11>-11,M10.1.0,M4.1.0': 'Australia/Lord_Howe',
  '\u003c+10>-10':
    'Antarctica/DumontDUrville Asia/Ust-Nera Asia/Vladivostok Pacific/Chuuk Pacific/Port_Moresby',
  '\u003c+11>-11':
    'Asia/Magadan Asia/Sakhalin Asia/Srednekolymsk Pacific/Bougainville Pacific/Efate Pacific/Guadalcanal Pacific/Kosrae Pacific/Noumea Pacific/Pohnpei',
  '\u003c+11>-11\u003c+12>,M10.1.0,M4.1.0/3': 'Pacific/Norfolk',
  '\u003c+1245>-12:45\u003c+1345>,M9.5.0/2:45,M4.1.0/3:45': 'Pacific/Chatham',
  '\u003c+12>-12':
    'Asia/Anadyr Asia/Kamchatka Pacific/Fiji Pacific/Funafuti Pacific/Kwajalein Pacific/Majuro Pacific/Nauru Pacific/Tarawa Pacific/Wake Pacific/Wallis',
  '\u003c+13>-13': 'Pacific/Apia Pacific/Fakaofo Pacific/Kanton Pacific/Tongatapu',
  '\u003c+14>-14': 'Pacific/Kiritimati',
  '\u003c-01>1': 'Atlantic/Cape_Verde',
  '\u003c-01>1\u003c+00>,M3.5.0/0,M10.5.0/1': 'Atlantic/Azores',
  '\u003c-02>2': 'America/Noronha Atlantic/South_Georgia',
  '\u003c-03>3':
    'America/Araguaina America/Argentina/Buenos_Aires America/Argentina/Catamarca America/Argentina/Cordoba America/Argentina/Jujuy America/Argentina/La_Rioja America/Argentina/Mendoza America/Argentina/Rio_Gallegos America/Argentina/Salta America/Argentina/San_Juan America/Argentina/San_Luis America/Argentina/Tucuman America/Argentina/Ushuaia America/Asuncion America/Bahia America/Belem America/Cayenne America/Coyhaique America/Fortaleza America/Maceio America/Montevideo America/Paramaribo America/Punta_Arenas America/Recife America/Santarem America/Sao_Paulo Antarctica/Palmer Antarctica/Rothera Atlantic/Stanley',
  '\u003c-03>3\u003c-02>,M3.2.0,M11.1.0': 'America/Miquelon',
  '\u003c-04>4':
    'America/Boa_Vista America/Campo_Grande America/Caracas America/Cuiaba America/Guyana America/La_Paz America/Manaus America/Porto_Velho',
  '\u003c-04>4\u003c-03>,M9.1.6/24,M4.1.6/24': 'America/Santiago',
  '\u003c-05>5': 'America/Bogota America/Eirunepe America/Guayaquil America/Lima America/Rio_Branco',
  '\u003c-06>6': 'Pacific/Galapagos',
  '\u003c-06>6\u003c-05>,M9.1.6/22,M4.1.6/22': 'Pacific/Easter',
  '\u003c-08>8': 'Pacific/Pitcairn',
  '\u003c-0930>9:30': 'Pacific/Marquesas',
  '\u003c-09>9': 'Pacific/Gambier',
  '\u003c-10>10': 'Pacific/Rarotonga Pacific/Tahiti',
  '\u003c-11>11': 'Pacific/Niue',
  'ACST-9:30': 'Australia/Darwin',
  'ACST-9:30ACDT,M10.1.0,M4.1.0/3': 'Australia/Adelaide Australia/Broken_Hill',
  'AEST-10': 'Australia/Brisbane Australia/Lindeman',
  'AEST-10AEDT,M10.1.0,M4.1.0/3':
    'Antarctica/Macquarie Australia/Hobart Australia/Melbourne Australia/Sydney',
  'AKST9AKDT,M3.2.0,M11.1.0':
    'America/Anchorage America/Juneau America/Metlakatla America/Nome America/Sitka America/Yakutat',
  AST4: 'America/Anguilla America/Antigua America/Aruba America/Barbados America/Blanc-Sablon America/Curacao America/Dominica America/Grenada America/Guadeloupe America/Kralendijk America/Lower_Princes America/Marigot America/Martinique America/Montserrat America/Port_of_Spain America/Puerto_Rico America/Santo_Domingo America/St_Barthelemy America/St_Kitts America/St_Lucia America/St_Thomas America/St_Vincent America/Tortola',
  'AST4ADT,M3.2.0,M11.1.0':
    'America/Glace_Bay America/Goose_Bay America/Halifax America/Moncton America/Thule Atlantic/Bermuda',
  'AWST-8': 'Australia/Perth',
  'CAT-2':
    'Africa/Blantyre Africa/Bujumbura Africa/Gaborone Africa/Harare Africa/Juba Africa/Khartoum Africa/Kigali Africa/Lubumbashi Africa/Lusaka Africa/Maputo Africa/Windhoek',
  'CET-1': 'Africa/Algiers Africa/Tunis',
  'CET-1CEST,M3.5.0,M10.5.0/3':
    'Africa/Ceuta Arctic/Longyearbyen Europe/Amsterdam Europe/Andorra Europe/Belgrade Europe/Berlin Europe/Bratislava Europe/Brussels Europe/Budapest Europe/Busingen Europe/Copenhagen Europe/Gibraltar Europe/Ljubljana Europe/Luxembourg Europe/Madrid Europe/Malta Europe/Monaco Europe/Oslo Europe/Paris Europe/Podgorica Europe/Prague Europe/Rome Europe/San_Marino Europe/Sarajevo Europe/Skopje Europe/Stockholm Europe/Tirane Europe/Vaduz Europe/Vatican Europe/Vienna Europe/Warsaw Europe/Zagreb Europe/Zurich',
  'CST-8': 'Asia/Macau Asia/Shanghai Asia/Taipei',
  'CST5CDT,M3.2.0/0,M11.1.0/1': 'America/Havana',
  CST6: 'America/Bahia_Banderas America/Belize America/Chihuahua America/Costa_Rica America/Edmonton America/El_Salvador America/Guatemala America/Inuvik America/Managua America/Merida America/Mexico_City America/Monterrey America/Regina America/Swift_Current America/Tegucigalpa',
  'CST6CDT,M3.2.0,M11.1.0':
    'America/Chicago America/Indiana/Knox America/Indiana/Tell_City America/Matamoros America/Menominee America/North_Dakota/Beulah America/North_Dakota/Center America/North_Dakota/New_Salem America/Ojinaga America/Rankin_Inlet America/Resolute',
  'ChST-10': 'Pacific/Guam Pacific/Saipan',
  'EAT-3':
    'Africa/Addis_Ababa Africa/Asmara Africa/Dar_es_Salaam Africa/Djibouti Africa/Kampala Africa/Mogadishu Africa/Nairobi Indian/Antananarivo Indian/Comoro Indian/Mayotte',
  'EET-2': 'Africa/Tripoli Europe/Kaliningrad',
  'EET-2EEST,M3.4.4/50,M10.4.4/50': 'Asia/Gaza Asia/Hebron',
  'EET-2EEST,M3.5.0/0,M10.5.0/0': 'Asia/Beirut',
  'EET-2EEST,M3.5.0/3,M10.5.0/4':
    'Asia/Famagusta Asia/Nicosia Europe/Athens Europe/Bucharest Europe/Chisinau Europe/Helsinki Europe/Kyiv Europe/Mariehamn Europe/Riga Europe/Sofia Europe/Tallinn Europe/Vilnius',
  'EET-2EEST,M4.5.5/0,M10.5.4/24': 'Africa/Cairo',
  EST5: 'America/Atikokan America/Cancun America/Cayman America/Jamaica America/Panama America/Winnipeg',
  'EST5EDT,M3.2.0,M11.1.0':
    'America/Detroit America/Grand_Turk America/Indiana/Indianapolis America/Indiana/Marengo America/Indiana/Petersburg America/Indiana/Vevay America/Indiana/Vincennes America/Indiana/Winamac America/Iqaluit America/Kentucky/Louisville America/Kentucky/Monticello America/Nassau America/New_York America/Port-au-Prince America/Toronto',
  GMT0: 'Africa/Abidjan Africa/Accra Africa/Bamako Africa/Banjul Africa/Bissau Africa/Conakry Africa/Dakar Africa/Freetown Africa/Lome Africa/Monrovia Africa/Nouakchott Africa/Ouagadougou Africa/Sao_Tome America/Danmarkshavn Atlantic/Reykjavik Atlantic/St_Helena',
  'GMT0BST,M3.5.0/1,M10.5.0': 'Europe/Guernsey Europe/Isle_of_Man Europe/Jersey Europe/London',
  'HKT-8': 'Asia/Hong_Kong',
  HST10: 'Pacific/Honolulu',
  'HST10HDT,M3.2.0,M11.1.0': 'America/Adak',
  'IST-1GMT0,M10.5.0,M3.5.0/1': 'Europe/Dublin',
  'IST-2IDT,M3.4.4/26,M10.5.0': 'Asia/Jerusalem',
  'IST-5:30': 'Asia/Kolkata',
  'JST-9': 'Asia/Tokyo',
  'KST-9': 'Asia/Pyongyang Asia/Seoul',
  'MSK-3': 'Europe/Kirov Europe/Moscow Europe/Simferopol Europe/Volgograd',
  MST7: 'America/Creston America/Dawson America/Dawson_Creek America/Fort_Nelson America/Hermosillo America/Mazatlan America/Phoenix America/Vancouver America/Whitehorse',
  'MST7MDT,M3.2.0,M11.1.0': 'America/Boise America/Cambridge_Bay America/Ciudad_Juarez America/Denver',
  'NST3:30NDT,M3.2.0,M11.1.0': 'America/St_Johns',
  'NZST-12NZDT,M9.5.0,M4.1.0/3': 'Antarctica/McMurdo Pacific/Auckland',
  'PKT-5': 'Asia/Karachi',
  'PST-8': 'Asia/Manila',
  'PST8PDT,M3.2.0,M11.1.0': 'America/Los_Angeles America/Tijuana',
  'SAST-2': 'Africa/Johannesburg Africa/Maseru Africa/Mbabane',
  SST11: 'Pacific/Midway Pacific/Pago_Pago',
  UTC0: 'UTC',
  'WAT-1':
    'Africa/Bangui Africa/Brazzaville Africa/Douala Africa/Kinshasa Africa/Lagos Africa/Libreville Africa/Luanda Africa/Malabo Africa/Ndjamena Africa/Niamey Africa/Porto-Novo',
  'WET0WEST,M3.5.0/1,M10.5.0': 'Atlantic/Canary Atlantic/Faroe Atlantic/Madeira Europe/Lisbon',
  'WIB-7': 'Asia/Jakarta Asia/Pontianak',
  'WIT-9': 'Asia/Jayapura',
  'WITA-8': 'Asia/Makassar',
};

// The rules for each name of a time zone.
const zoneRules = new Map();
for (const [rules, names] of Object.entries(ZONE_RULES))
  for (const name of names.split(' ')) zoneRules.set(name, rules);
