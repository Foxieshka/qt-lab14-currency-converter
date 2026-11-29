#ifndef RATEPROVIDER_H
#define RATEPROVIDER_H

#include "ratetable.h"

// Встроенный справочник курсов — резервный источник данных.
//
// Используется, когда сеть недоступна: приложение остаётся рабочим,
// а в интерфейсе явно указано, что курсы демонстрационные.
class RateProvider
{
public:
    static RateTable builtInTable();
    static QString builtInSource();
};

#endif // RATEPROVIDER_H
