#include "ui.h"
#include "fixtures.h"
#include "store.h"
#include "updater.h"

#include <SettingsGyver.h>

static SettingsGyver sett("DMX пульт", &db);

// Показывает только те регуляторы, которые есть у прожектора или группы
static void drawControls(sets::Builder &b, uint8_t unit, const Model &m, const String &title)
{
    sets::Group g(b, title);
    b.Slider(fixtureKey(unit, P_DIM), "Яскравість", 0, 255, 5);
    if (m.has(CH_R))
    {
        b.Color(fixtureKey(unit, P_COLOR), "Колір");
        b.Slider(fixtureKey(unit, P_HUE), "Відтінок", 0, 359, 1);
    }
    if (m.has(CH_W)) b.Slider(fixtureKey(unit, P_WHITE), "Білий", 0, 255, 5);
    if (m.has(CH_A)) b.Slider(fixtureKey(unit, P_AMBER), "Бурштиновий", 0, 255, 5);
    if (m.has(CH_WARM)) b.Slider(fixtureKey(unit, P_WARM), "Теплий", 0, 255, 5);
    if (m.has(CH_COLD)) b.Slider(fixtureKey(unit, P_COLD), "Холодний", 0, 255, 5);
    if (m.has(CH_STROBE)) b.Slider(fixtureKey(unit, P_STROBE), "Стробоскоп", 0, 255, 5);
    if (m.has(CH_EFFECT)) b.Select(fixtureKey(unit, P_EFFECT), "Ефект", EFFECT_OPTIONS);
    if (m.has(CH_SPEED)) b.Slider(fixtureKey(unit, P_SPEED), "Швидкість ефекту", 0, 255, 5);
}

static void drawGroup(sets::Builder &b, uint8_t group, const char *title)
{
    uint8_t single;
    uint8_t n = groupSize(group, &single);
    if (n == 1) drawControls(b, single, fixtureModel(single), fixtureName(single));
    else if (n > 1) drawControls(b, group, groupModel(group), title);
}

static void drawLight(sets::Builder &b)
{
    {
        sets::Group g(b);
        b.Slider(keys::master, "Загальна яскравість", 0, 255, 5);
    }

    static uint8_t tab = 0; // 0 - все, дальше установленные прожекторы по порядку
    uint8_t shown[MAX_FIXTURES], count = 0;
    String tabs = "Всі";
    for (uint8_t i = 0; i < MAX_FIXTURES; i++)
    {
        if (!fixtureInstalled(i)) continue;
        shown[count++] = i;
        tabs += ';';
        tabs += fixtureName(i);
    }

    if (b.Tabs(keys::ui_tab, tabs, &tab)) b.reload();
    if (tab > count) tab = 0;

    if (!count)
    {
        b.Paragraph("Немає прожекторів", "Додайте їх у меню «Налаштування»");
    }
    else if (tab == 0)
    {
        drawGroup(b, GROUP_COLOR, "Усі кольорові");
        drawGroup(b, GROUP_WHITE, "Усі білі");
    }
    else
    {
        uint8_t i = shown[tab - 1];
        drawControls(b, i, fixtureModel(i), fixtureName(i));
    }

    b.Button(keys::ui_reset, "Скинути все");
}

static void drawFixtureSettings(sets::Builder &b)
{
    sets::Menu menu(b, "Прожектори");

    String problems = fixturesProblems();
    if (problems.length()) b.Paragraph("Увага!", problems);

    String models = modelOptions();
    for (uint8_t i = 0; i < MAX_FIXTURES; i++)
    {
        sets::Group g(b, String("Прожектор ") + (i + 1));
        b.Select(fixtureKey(i, P_MODEL), "Модель", models);
        if (!fixtureInstalled(i)) continue;

        const Model &m = fixtureModel(i);
        b.Input(fixtureKey(i, P_NAME), "Назва");
        b.Number(fixtureKey(i, P_ADDR), "Перший канал", nullptr, 1, 512 - m.size);

        char screen[8];
        snprintf(screen, sizeof(screen), "%c%03u", m.menu, fixtureAddr(i));
        b.Label("На екрані прожектора", screen);
        b.Label("Займає канали", String(fixtureAddr(i)) + " - " + (fixtureAddr(i) + m.size - 1));
    }
}

static void drawSettings(sets::Builder &b)
{
    sets::Menu menu(b, "Налаштування");

    drawFixtureSettings(b);

    {
        sets::Menu wifi(b, "WiFi");
        b.Input(keys::wifi_ssid, "SSID");
        b.Pass(keys::wifi_pass, "Password");
        b.Button(keys::ui_wifi_apply, "Save & Restart");
    }
    {
        sets::Menu upd(b, "Оновлення");
        b.Label("Версія", FW_VERSION);
        b.Select(keys::ota_mode, "Встановлювати", "Коли світло вимкнене;Одразу;Тільки кнопкою");
        b.Button(keys::ui_ota_check, "Перевірити оновлення");
        if (otaStatus().length()) b.Label("Стан", otaStatus());
        if (otaNewVersion().length())
        {
            b.Label("Доступна версія", otaNewVersion());
            b.Paragraph("Що нового", otaNotes());
            b.Button(keys::ui_ota_install, "Встановити зараз");
        }
    }
}

// Обработка не зависит от того, что сейчас нарисовано: у другого телефона
// может быть открыта другая вкладка
static void onAction(sets::Builder &b)
{
    switch (b.build.id)
    {
    case keys::ui_reset:
        fixturesReset();
        b.reload();
        break;

    case keys::ui_wifi_apply:
        db.update(); // сохранить, не дожидаясь таймаута
        ESP.restart();
        break;

    case keys::ui_ota_check: otaRequestCheck(); break;
    case keys::ui_ota_install: otaRequestInstall(); break;

    default:
        if (fixturesOnSet(b.build.id)) b.reload();
        break;
    }
}

static void build(sets::Builder &b)
{
    if (b.build.isAction()) onAction(b);
    drawLight(b);
    drawSettings(b);
}

void uiInit()
{
    sett.begin();
    sett.onBuild(build);
    sett.setVersion(FW_VERSION);
    sett.config.theme = sets::Colors::Mint;
}

void uiTick() { sett.tick(); }
void uiReload() { sett.reload(); }
bool uiFocused() { return sett.focused(); }
