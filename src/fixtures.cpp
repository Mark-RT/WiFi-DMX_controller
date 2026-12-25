#include "fixtures.h"
#include "store.h"

// Порядок моделей хранится в базе: не менять, новые добавлять в конец.
// Каналы взяты из официальных инструкций Free Color.
static const Model MODELS[] = {
    //                               меню  кан.  dim  R  G  B  W  A  WW CW str fx spd
    {"Не встановлено",               ' ',  0,   {0,   0, 0, 0, 0, 0, 0, 0, 0,  0, 0}},
    {"P1815 RGBWA (9 каналів)",      'A',  9,   {1,   2, 3, 4, 5, 6, 0, 0, 7,  8, 9}},
    {"P1815 RGBWA (5 каналів)",      'd',  5,   {0,   1, 2, 3, 4, 5, 0, 0, 0,  0, 0}},
    {"P1810 RGBW (8 каналів)",       'A',  8,   {1,   2, 3, 4, 5, 0, 0, 0, 6,  7, 8}},
    {"P1810 RGBW (4 канали)",        'd',  4,   {0,   1, 2, 3, 4, 0, 0, 0, 0,  0, 0}},
    {"COB200 White (6 каналів)",     'A',  6,   {1,   0, 0, 0, 0, 0, 2, 3, 4,  5, 0}},
    {"COB200 White (2 канали)",      'd',  2,   {0,   0, 0, 0, 0, 0, 1, 2, 0,  0, 0}},
};
#define MODEL_COUNT (sizeof(MODELS) / sizeof(MODELS[0]))
#define MODEL_P1815 1
#define MODEL_COB200 5

// Канал эффектов: 51-100 цвета, 101-150 скачки, 151-200 плавно, 201-250 пульс, 251-255 звук
const char EFFECT_OPTIONS[] = "Немає;Кольори;Стрибки;Плавна зміна;Пульсація;Під музику";
static const uint8_t EFFECT_VALUES[] = {0, 75, 125, 175, 225, 253};

struct State
{
    uint8_t model;
    uint16_t addr;
    uint8_t dim, r, g, b, white, amber, warm, cold, strobe, effect, speed;
};
static State state[MAX_FIXTURES];
static uint8_t master = 255;

size_t fixtureKey(uint8_t unit, Param p)
{
    return keys::fixtures + unit * keys::fixture_step + p;
}

static uint8_t getByte(size_t key)
{
    return constrain(db.get(key).toInt(), 0, 255);
}

static uint32_t hueToRgb(int hue)
{
    hue = constrain(hue, 0, 359);
    uint8_t up = (hue % 60) * 255 / 60, down = 255 - up;
    uint8_t r = 0, g = 0, b = 0;
    switch (hue / 60)
    {
    case 0: r = 255, g = up; break;
    case 1: r = down, g = 255; break;
    case 2: g = 255, b = up; break;
    case 3: g = down, b = 255; break;
    case 4: r = up, b = 255; break;
    case 5: r = 255, b = down; break;
    }
    return (uint32_t)r << 16 | (uint32_t)g << 8 | b;
}

void fixturesInit()
{
    db.init(keys::master, 255);

    for (uint8_t i = 0; i < MAX_UNITS; i++)
    {
        if (i < MAX_FIXTURES)
        {
            db.init(fixtureKey(i, P_MODEL), i < 2 ? MODEL_P1815 : (i == 2 ? MODEL_COB200 : 0));
            db.init(fixtureKey(i, P_ADDR), 1 + i * 16);
            db.init(fixtureKey(i, P_NAME), "");
        }
        db.init(fixtureKey(i, P_DIM), 255);
        db.init(fixtureKey(i, P_COLOR), 0);
        db.init(fixtureKey(i, P_HUE), 0);
        db.init(fixtureKey(i, P_WHITE), 0);
        db.init(fixtureKey(i, P_AMBER), 0);
        db.init(fixtureKey(i, P_WARM), 0);
        db.init(fixtureKey(i, P_COLD), 0);
        db.init(fixtureKey(i, P_STROBE), 0);
        db.init(fixtureKey(i, P_EFFECT), 0);
        db.init(fixtureKey(i, P_SPEED), 128);
    }
    fixturesLoad();
}

void fixturesLoad()
{
    master = getByte(keys::master);
    for (uint8_t i = 0; i < MAX_FIXTURES; i++)
    {
        State &s = state[i];
        s.model = getByte(fixtureKey(i, P_MODEL));
        if (s.model >= MODEL_COUNT) s.model = 0;
        s.addr = constrain(db.get(fixtureKey(i, P_ADDR)).toInt(), 0, 999);
        s.dim = getByte(fixtureKey(i, P_DIM));
        uint32_t color = db.get(fixtureKey(i, P_COLOR)).toInt();
        s.r = color >> 16, s.g = color >> 8, s.b = color;
        s.white = getByte(fixtureKey(i, P_WHITE));
        s.amber = getByte(fixtureKey(i, P_AMBER));
        s.warm = getByte(fixtureKey(i, P_WARM));
        s.cold = getByte(fixtureKey(i, P_COLD));
        s.strobe = getByte(fixtureKey(i, P_STROBE));
        s.effect = getByte(fixtureKey(i, P_EFFECT));
        if (s.effect >= sizeof(EFFECT_VALUES)) s.effect = 0;
        s.speed = getByte(fixtureKey(i, P_SPEED));
    }
}

void fixturesReset()
{
    static const Param params[] = {P_COLOR, P_HUE, P_WHITE, P_AMBER, P_WARM, P_COLD, P_STROBE, P_EFFECT};
    for (uint8_t i = 0; i < MAX_UNITS; i++)
        for (Param p : params) db.set(fixtureKey(i, p), 0);
    fixturesLoad();
}

// ================= Изменения из веба =================

static bool supports(const Model &m, Param p)
{
    switch (p)
    {
    case P_DIM: return m.size;
    case P_COLOR:
    case P_HUE: return m.has(CH_R);
    case P_WHITE: return m.has(CH_W);
    case P_AMBER: return m.has(CH_A);
    case P_WARM: return m.has(CH_WARM);
    case P_COLD: return m.has(CH_COLD);
    case P_STROBE: return m.has(CH_STROBE);
    case P_EFFECT: return m.has(CH_EFFECT);
    case P_SPEED: return m.has(CH_SPEED);
    default: return false;
    }
}

static bool inGroup(uint8_t i, uint8_t group)
{
    return group == GROUP_COLOR ? fixtureModel(i).isColor() : fixtureModel(i).isWhite();
}

// Имя попадает в список вкладок, где ';' - разделитель
static void cleanName(size_t key)
{
    String name = db.get(key).toString();
    name.replace(';', ' ');
    name.replace('\n', ' ');
    name.trim();
    if (name.length() > 32)
    {
        int len = 32;
        while (len && (name[len] & 0xC0) == 0x80) len--; // не резать букву UTF-8 пополам
        name.remove(len);
    }
    db.set(key, name);
}

bool fixturesOnSet(size_t id)
{
    bool reload = false;

    if (id >= keys::fixtures && id < keys::fixtures + MAX_UNITS * keys::fixture_step)
    {
        uint8_t unit = (id - keys::fixtures) / keys::fixture_step;
        Param p = (Param)((id - keys::fixtures) % keys::fixture_step);

        if (unit < MAX_FIXTURES && p <= P_NAME)
        {
            if (p == P_NAME) cleanName(id);
            reload = true;
        }
        else
        {
            // ползунок оттенка только задаёт цвет
            if (p == P_HUE) db.set(fixtureKey(unit, P_COLOR), hueToRgb(db.get(id).toInt()));

            // группа раздаёт значение всем своим прожекторам
            if (unit >= MAX_FIXTURES)
            {
                int value = db.get(id).toInt();
                int color = db.get(fixtureKey(unit, P_COLOR)).toInt();
                for (uint8_t i = 0; i < MAX_FIXTURES; i++)
                {
                    if (!inGroup(i, unit) || !supports(fixtureModel(i), p)) continue;
                    db.set(fixtureKey(i, p), value);
                    if (p == P_HUE) db.set(fixtureKey(i, P_COLOR), color);
                }
            }
        }
    }

    fixturesLoad();
    return reload;
}

// ================= DMX =================

static uint8_t scale(uint8_t a, uint8_t b)
{
    return ((uint16_t)a * b + 127) / 255;
}

static bool addrValid(const State &s)
{
    return s.addr >= 1 && s.addr + MODELS[s.model].size - 1 <= 511;
}

void fixturesRender(uint8_t *frame)
{
    memset(frame, 0, 512);

    for (const State &s : state)
    {
        const Model &m = MODELS[s.model];
        if (!m.size || !addrValid(s)) continue;

        uint8_t *out = frame + s.addr - 1; // каналы модели считаются с 1
        uint8_t dim = scale(s.dim, master);
        // у режимов без канала яркости гасим сами цвета
        uint8_t k = m.has(CH_DIM) ? 255 : dim;

        auto put = [&](Channel c, uint8_t value) {
            if (m.has(c)) out[m.ch[c]] = value;
        };
        put(CH_DIM, dim);
        put(CH_R, scale(s.r, k));
        put(CH_G, scale(s.g, k));
        put(CH_B, scale(s.b, k));
        put(CH_W, scale(s.white, k));
        put(CH_A, scale(s.amber, k));
        put(CH_WARM, scale(s.warm, k));
        put(CH_COLD, scale(s.cold, k));
        put(CH_STROBE, s.strobe);
        put(CH_EFFECT, EFFECT_VALUES[s.effect]);
        put(CH_SPEED, s.effect ? s.speed : 0);
    }
}

uint16_t fixturesLastChannel()
{
    uint16_t last = 0;
    for (const State &s : state)
        if (MODELS[s.model].size && addrValid(s)) last = max<uint16_t>(last, s.addr + MODELS[s.model].size - 1);
    return last;
}

bool fixturesLit()
{
    for (const State &s : state)
    {
        const Model &m = MODELS[s.model];
        if (!m.size || !scale(s.dim, master)) continue;
        if (m.isColor() && (s.r || s.g || s.b)) return true;
        if (m.has(CH_W) && s.white) return true;
        if (m.has(CH_A) && s.amber) return true;
        if (m.isWhite() && (s.warm || s.cold)) return true;
        if (m.has(CH_EFFECT) && s.effect) return true;
    }
    return false;
}

String fixturesProblems()
{
    String res;
    for (uint8_t i = 0; i < MAX_FIXTURES; i++)
    {
        const State &a = state[i];
        if (!MODELS[a.model].size) continue;
        if (!addrValid(a))
        {
            res += fixtureName(i) + ": адреса має бути від 1 до " + (512 - MODELS[a.model].size) + ". ";
            continue;
        }
        for (uint8_t j = i + 1; j < MAX_FIXTURES; j++)
        {
            const State &b = state[j];
            if (!MODELS[b.model].size || !addrValid(b)) continue;
            if (a.addr < b.addr + MODELS[b.model].size && b.addr < a.addr + MODELS[a.model].size)
                res += fixtureName(i) + " і " + fixtureName(j) + ": канали перетинаються. ";
        }
    }
    return res;
}

// ================= Справочное =================

const Model &fixtureModel(uint8_t i) { return MODELS[state[i].model]; }
bool fixtureInstalled(uint8_t i) { return fixtureModel(i).size; }
uint16_t fixtureAddr(uint8_t i) { return state[i].addr; }

String fixtureName(uint8_t i)
{
    String name = db.get(fixtureKey(i, P_NAME)).toString();
    if (!name.length()) name = String("Прожектор ") + (i + 1);
    return name;
}

String modelOptions()
{
    String res;
    for (const Model &m : MODELS)
    {
        if (res.length()) res += ';';
        res += m.name;
    }
    return res;
}

Model groupModel(uint8_t group)
{
    Model res = MODELS[0];
    for (uint8_t i = 0; i < MAX_FIXTURES; i++)
    {
        if (!inGroup(i, group)) continue;
        const Model &m = fixtureModel(i);
        res.size = max(res.size, m.size);
        for (uint8_t c = 0; c < CH_COUNT; c++) res.ch[c] |= m.ch[c];
    }
    return res;
}

uint8_t groupSize(uint8_t group, uint8_t *single)
{
    uint8_t n = 0;
    for (uint8_t i = 0; i < MAX_FIXTURES; i++)
    {
        if (!inGroup(i, group)) continue;
        if (single) *single = i;
        n++;
    }
    return n;
}
