// База данных настроек и её ключи
#pragma once
#include <GyverDBFile.h>

extern GyverDBFile db;

namespace keys
{
enum : size_t
{
    // Номера 0..16 занимала версия 2.4. SSID и пароль должны остаться под прежними
    // номерами, иначе после обновления по воздуху контроллер потеряет WiFi.
    wifi_ssid = 14,
    wifi_pass = 15,
    last_v2 = 16,

    master = 100, // общая яркость
    ota_mode,     // когда ставить обновления, см. OtaMode
    ota_ver,      // версия, которую ставили последней
    ota_tries,    // сколько раз её ставили

    // кнопки и вкладки, в базе не хранятся
    ui_tab = 200,
    ui_reset,
    ui_wifi_apply,
    ui_ota_check,
    ui_ota_install,

    // настройки прожекторов: fixtures + номер * fixture_step + Param
    fixtures = 1000,
    fixture_step = 32,
};
}
