// Прожекторы: модели, настройки, состояние и расчёт DMX-кадра
#pragma once
#include <Arduino.h>

#define MAX_FIXTURES 8

// Группы хранятся рядом с прожекторами и имеют те же параметры света
#define GROUP_COLOR MAX_FIXTURES       // все цветные
#define GROUP_WHITE (MAX_FIXTURES + 1) // все белые
#define MAX_UNITS (MAX_FIXTURES + 2)

// Параметры прожектора в базе. Порядок не менять, новые добавлять в конец
enum Param : uint8_t
{
    P_MODEL,
    P_ADDR,
    P_NAME,
    P_DIM,
    P_COLOR,
    P_HUE,
    P_WHITE,
    P_AMBER,
    P_WARM,
    P_COLD,
    P_STROBE,
    P_EFFECT,
    P_SPEED,
};

// Назначение каналов прожектора
enum Channel : uint8_t
{
    CH_DIM,
    CH_R,
    CH_G,
    CH_B,
    CH_W,
    CH_A,
    CH_WARM,
    CH_COLD,
    CH_STROBE,
    CH_EFFECT,
    CH_SPEED,
    CH_COUNT,
};

struct Model
{
    const char *name;
    char menu;            // буква режима на экране прожектора: A001 или d001
    uint8_t size;         // сколько каналов занимает
    uint8_t ch[CH_COUNT]; // номер канала для каждой функции, 0 - функции нет

    bool has(Channel c) const { return ch[c]; }
    bool isColor() const { return ch[CH_R]; }
    bool isWhite() const { return ch[CH_WARM] || ch[CH_COLD]; }
};

size_t fixtureKey(uint8_t unit, Param p);

void fixturesInit();                      // создать настройки по умолчанию
void fixturesLoad();                      // перечитать состояние из базы
void fixturesReset();                     // погасить всё, яркость не трогать
bool fixturesOnSet(size_t id);            // обработать изменение из веба. true - нужна перезагрузка страницы
void fixturesRender(uint8_t *frame);      // рассчитать кадр, frame[1..511]
uint16_t fixturesLastChannel();           // последний занятый канал
bool fixturesLit();                       // светит ли хоть один прожектор
String fixturesProblems();                // пересечения и выход за границы адресов

const Model &fixtureModel(uint8_t i);     // модель прожектора
bool fixtureInstalled(uint8_t i);
uint16_t fixtureAddr(uint8_t i);
String fixtureName(uint8_t i);
String modelOptions();                    // список моделей для веба
Model groupModel(uint8_t group);          // функции, которые есть хоть у одного в группе
uint8_t groupSize(uint8_t group, uint8_t *single = nullptr);

extern const char EFFECT_OPTIONS[];
