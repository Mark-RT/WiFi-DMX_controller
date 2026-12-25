#include "updater.h"
#include "store.h"

#include <AutoOTA.h>
#include <ESP8266HTTPClient.h>

#define OTA_URL "https://raw.githubusercontent.com/Mark-RT/myUpdater/main/WiFiDMX3/project.json"
#define OTA_PERIOD 150000ul // мс между автоматическими проверками
#define OTA_MAX_TRIES 3     // сколько раз подряд ставить одну и ту же версию

static AutoOTA ota(FW_VERSION, OTA_URL);
static String newVersion, notes, binUrl, status;
static bool wantCheck = false, wantInstall = false;

void otaInit()
{
    db.init(keys::ota_mode, OTA_WHEN_DARK);
    db.init(keys::ota_ver, "");
    db.init(keys::ota_tries, 0);
}

void otaRequestCheck() { wantCheck = true; }
void otaRequestInstall() { wantInstall = true; }
const String &otaNewVersion() { return newVersion; }
const String &otaNotes() { return notes; }
const String &otaStatus() { return status; }

static bool check()
{
    String ver, text, url;
    if (ota.checkUpdate(&ver, &text, &url))
    {
        ota.hasUpdate(); // сбросить флаг, иначе следующая проверка вернёт пустые строки
        newVersion = ver;
        notes = text;
        binUrl = url;
        status = "Доступна інша версія";
        return true;
    }

    if (ota.getError() == AutoOTA::Error::NoUpdates)
    {
        newVersion = "";
        status = "Встановлена остання версія";
    }
    else
    {
        status = String("Не вдалося перевірити, помилка ") + (int)ota.getError();
    }
    return false;
}

// Перезагружает контроллер при успехе. Файл ставится, только если скачан целиком
static void install()
{
    BearSSL::WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(10000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    if (!http.begin(client, binUrl))
    {
        status = "Неправильна адреса прошивки";
        return;
    }

    int code = http.GET();
    int size = http.getSize();
    if (code != HTTP_CODE_OK || size <= 0)
    {
        status = String("Не вдалося завантажити, код ") + code;
    }
    else if (!Update.begin(size, U_FLASH))
    {
        status = "Замало місця для прошивки";
    }
    else
    {
        size_t written = Update.writeStream(http.getStream());
        // без аргумента end() отклоняет недокачанный файл
        if (written == (size_t)size && Update.end())
        {
            int tries = db.get(keys::ota_ver).toString() == newVersion ? db.get(keys::ota_tries).toInt() : 0;
            db.set(keys::ota_ver, newVersion);
            db.set(keys::ota_tries, tries + 1);
            db.update();
            http.end();
            delay(200);
            ESP.restart();
        }
        else
        {
            status = String("Прошивку не завантажено повністю: ") + written + " з " + size;
            Update.end();
        }
    }
    http.end();
}

// Если GitHub отдаёт старый файл с новым номером, не прошиваться по кругу
static bool triedTooMuch()
{
    return db.get(keys::ota_ver).toString() == newVersion && db.get(keys::ota_tries).toInt() >= OTA_MAX_TRIES;
}

// "3.10" новее "3.9"
static bool isNewer(const char *a, const char *b)
{
    while (*a || *b)
    {
        long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
        if (x != y) return x > y;
        if (*a && *a++ != '.') return false;
        if (*b && *b++ != '.') return false;
    }
    return false;
}

bool otaTick(bool allowDark)
{
    static uint32_t timer = 0;

    if (wantCheck)
    {
        wantCheck = false;
        check();
        return true;
    }

    if (wantInstall)
    {
        wantInstall = false;
        if (check()) install(); // ссылка и версия могли измениться
        return true;
    }

    uint8_t mode = db.get(keys::ota_mode).toInt();
    if (mode == OTA_MANUAL || (mode == OTA_WHEN_DARK && !allowDark)) return false;
    if (WiFi.status() != WL_CONNECTED || millis() - timer < OTA_PERIOD) return false;

    // Сама ставится только более новая версия: прошитая по USB не должна откатиться
    // на опубликованную. Откатиться можно кнопкой.
    if (check() && isNewer(newVersion.c_str(), FW_VERSION))
    {
        if (triedTooMuch()) status = "Версія не встановилась, спробуйте кнопкою";
        else install();
    }
    timer = millis();
    return false;
}
