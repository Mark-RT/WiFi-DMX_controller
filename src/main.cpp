#include <Arduino.h>
#include <ESPDMX.h>
#include <LittleFS.h>
#include <Stamp.h>
#include <WiFiConnector.h>

#include "fixtures.h"
#include "store.h"
#include "ui.h"
#include "updater.h"

// GPIO02 (TXD1, D4) -> MAX3485
#define WIFI_LED 12 // D6
#define AP_LED 13   // D7

#define DMX_PERIOD 100            // мс между DMX-кадрами
#define DMX_MIN_CHANNELS 24       // кадр не короче, чем в версии 2.4
#define WIFI_RETRY_PERIOD 180000  // мс между попытками вернуться в сеть из режима точки доступа
#define DARK_BEFORE_UPDATE 300000 // мс без света, после которых можно обновляться

GyverDBFile db(&LittleFS, "/data.db"); // сам записывается в файл при изменениях
DMXESPSerial dmx;

void dmxTick()
{
    static uint32_t timer = 0;
    static uint8_t frame[512];
    static uint16_t channels = 0;

    if (millis() - timer < DMX_PERIOD) return;
    timer = millis();

    // Кадр только растёт: убранный прожектор должен получить нули, а не замереть
    uint16_t need = max<uint16_t>(DMX_MIN_CHANNELS, fixturesLastChannel());
    if (need > channels)
    {
        channels = need;
        dmx.init(channels + 1); // библиотека считает стартовый байт за канал
    }

    fixturesRender(frame);
    for (uint16_t ch = 1; ch <= channels; ch++) dmx.write(ch, frame[ch]);
    dmx.update();
}

// ================= WiFi =================

void wifiConnect()
{
    WiFiConnector.connect(db[keys::wifi_ssid], db[keys::wifi_pass]);
}

void wifiInit()
{
    WiFiConnector.onConnect([]() {
        Serial.print("Connected. Local IP: ");
        Serial.println(WiFi.localIP());
    });
    WiFiConnector.onError([]() {
        Serial.print("WiFi error. AP IP: ");
        Serial.println(WiFi.softAPIP());
    });

    WiFiConnector.setName("WiFi-DMX_Controller");
    WiFiConnector.setPass("12345678");
    WiFiConnector.setTimeout(40);
    wifiConnect();
}

void wifiTick()
{
    static uint32_t timer = 0;

    WiFiConnector.tick();

    // Роутер мог загружаться дольше контроллера. Не мешаем тем, кто зашёл через точку доступа
    if (WiFiConnector.connected() || WiFiConnector.connecting() || WiFi.softAPgetStationNum())
    {
        timer = millis();
    }
    else if (millis() - timer >= WIFI_RETRY_PERIOD && (WiFi.getMode() & WIFI_AP) && db[keys::wifi_ssid].length())
    {
        timer = millis();
        wifiConnect();
    }

    bool ap = WiFi.getMode() & WIFI_AP;
    digitalWrite(WIFI_LED, WiFiConnector.connected());
    digitalWrite(AP_LED, WiFiConnector.connecting() ? (millis() / 500) % 2 : ap);
}

// ================= Обновления =================

void updateTick()
{
    static uint32_t litTimer = 0;
    if (fixturesLit() || uiFocused()) litTimer = millis();

    if (otaTick(millis() - litTimer >= DARK_BEFORE_UPDATE)) uiReload();
}

// ================= Запуск =================

void setup()
{
    Serial.begin(115200);
    Serial.println();

    pinMode(WIFI_LED, OUTPUT);
    pinMode(AP_LED, OUTPUT);

    LittleFS.begin();
    db.begin();
    db.init(keys::wifi_ssid, "");
    db.init(keys::wifi_pass, "");

    // убрать настройки версии 2.4, кроме WiFi
    for (size_t key = 0; key <= keys::last_v2; key++)
        if (key != keys::wifi_ssid && key != keys::wifi_pass) db.remove(key);

    fixturesInit();
    otaInit();

    setStampZone(2);
    wifiInit();
    uiInit();
}

void loop()
{
    wifiTick();
    uiTick();
    updateTick();
    dmxTick();
}
