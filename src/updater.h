// Обновление прошивки из репозитория myUpdater
#pragma once
#include <Arduino.h>

// Перед публикацией версия должна совпасть с project.json в myUpdater
#define FW_VERSION "3.0"

enum OtaMode : uint8_t
{
    OTA_WHEN_DARK, // когда свет погашен
    OTA_ALWAYS,    // сразу, как появится
    OTA_MANUAL,    // только кнопкой
};

void otaInit();
// allowDark - свет давно погашен и пультом никто не пользуется.
// Вернёт true, если изменился статус и страницу стоит перерисовать
bool otaTick(bool allowDark);

void otaRequestCheck();
void otaRequestInstall();

const String &otaNewVersion(); // пусто, если обновления нет
const String &otaNotes();
const String &otaStatus();
