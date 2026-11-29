# CurrencyConverter — конвертер валют с кэшированием (JSON/XML)

Лабораторная работа №14 по дисциплине «Основы кроссплатформенного программирования».

Приложение показывает курсы валют к рублю, конвертирует суммы, получает официальные
курсы ЦБ РФ по HTTP, кэширует их в JSON на один час и обменивается данными с внешними
системами через экспорт/импорт JSON и XML. Реализованы два подхода к сериализации:
DOM-подобный `QJsonDocument` для JSON и потоковый `QXmlStreamReader`/`QXmlStreamWriter`
для XML; форматы сравниваются по размеру файла и скорости записи и чтения прямо в окне.

## Возможности

* таблица курсов: код, название, курс в рублях за одну единицу (рубль — базовая валюта);
* конвертер суммы с `QDoubleValidator` (не более двух знаков после запятой) и
  автоматическим пересчётом при вводе;
* обновление курсов из открытого API `cbr-xml-daily.ru` (`QNetworkAccessManager`,
  асинхронный GET, таймаут 6 с);
* кэш курсов в JSON через `QStandardPaths::AppDataLocation` с проверкой срока давности
  (1 час): свежий кэш используется без запроса, устаревший помечается в интерфейсе;
* резервный встроенный справочник курсов, если сети нет;
* экспорт в JSON (`QJsonDocument`) и XML (`QXmlStreamWriter`);
* импорт JSON/XML с проверкой маркера формата, версии, кодов валют и положительных
  курсов; относительный путь разрешается от каталога данных;
* сравнение форматов: размер файла, время записи и среднее время разбора (200 прогонов)
  выводятся в таблицу интерфейса;
* обработка ошибок: повреждённый JSON/XML, пустой файл, неизвестный формат,
  отсутствующий файл — с показом `QMessageBox` и записью в журнал.

## Требования

* Qt 6.x (модули `widgets`, `network`);
* компилятор с поддержкой C++17 (MSVC 2022, MinGW, GCC, Clang);
* qmake.

## Сборка

### Qt Creator

1. `File → Open File or Project…` → `currency-converter.pro`.
2. Выбрать kit с Qt 6 и C++17.
3. `Build → Clean All`, затем `Build → Rebuild All`.

### Командная строка (Windows, MSVC)

```bat
call "C:\Qt\6.8.3\msvc2022_64\bin\qmake.exe" currency-converter.pro
nmake
```

### Linux/macOS

```sh
qmake currency-converter.pro
make -j4
```

### Скрипт проекта

```bat
tools\build_qt.bat tools\qt "Лабораторная 14\currency-converter" ^
    "Лабораторная 14\currency-converter\build" CurrencyConverter
```

Успех — строка `BUILD OK` и файл `build\CurrencyConverter.exe`.

## Запуск

```bat
build\CurrencyConverter.exe
```

Журнал `qDebug()` печатается в консоль (режим `console`) и дублируется в окне.

Каталог данных можно переопределить переменной окружения — это используется для
демонстрации и автотестов:

```bat
set APP_DATA_DIR=%CD%\data
build\CurrencyConverter.exe
```

При обычном запуске данные лежат в стандартном каталоге:

| Платформа / режим | Путь к кэшу и экспорту |
|---|---|
| Windows | `%APPDATA%\SKFU\CurrencyConverter\rates_cache.json` |
| Linux | `~/.local/share/SKFU/CurrencyConverter/rates_cache.json` |
| macOS | `~/Library/Application Support/SKFU/CurrencyConverter/rates_cache.json` |
| Переопределение | `%APP_DATA_DIR%\rates_cache.json` |
| Fallback | `<каталог exe>\data\rates_cache.json` |

Если штатный каталог недоступен (профиль только для чтения, песочница), приложение
не падает и не показывает диалог, а переходит на локальную папку `data/` рядом с
исполняемым файлом. Экспортированные файлы лежат в подкаталоге `exports/`.

## Кнопки и режимы

| Элемент | Действие |
|---|---|
| «Обновить курсы» | GET-запрос к API ЦБ РФ; при ошибке — встроенные курсы |
| «Экспорт JSON» | записать `exports/currency_rates.json` и обновить таблицу сравнения |
| «Экспорт XML» | записать `exports/currency_rates.xml` и обновить таблицу сравнения |
| «Сравнить форматы» | записать оба файла, измерить размер, запись и среднее чтение |
| «Импорт» | прочитать файл из поля «Файл импорта», проверить формат и заменить таблицу |
| «Обзор…» | выбрать файл импорта через `QFileDialog` |
| Поле «Сумма» | сумма для пересчёта; `QDoubleValidator` ограничивает ввод |
| Списки валют | выбор пары «из → в»; клик по строке таблицы подставляет валюту в «из» |
| Журнал | `[INIT]`, `[NET]`, `[CACHE]`, `[DATA]`, `[EXPORT]`, `[IMPORT]`, `[COMPARE]` |

## Форматы обмена

JSON (`exports/currency_rates.json`):

```json
{
    "format": "currency-converter",
    "version": 1,
    "base": "RUB",
    "source": "ЦБ РФ (cbr-xml-daily.ru)",
    "date": "2026-11-29T11:30:00+03:00",
    "exportedAt": "2026-11-29T12:40:00",
    "count": 55,
    "rates": [
        { "code": "RUB", "name": "Российский рубль", "rate": 1 },
        { "code": "USD", "name": "Доллар США", "rate": 82.2732 }
    ]
}
```

XML (`exports/currency_rates.xml`):

```xml
<?xml version="1.0" encoding="UTF-8"?>
<currencyRates format="currency-converter" version="1" base="RUB"
               source="ЦБ РФ (cbr-xml-daily.ru)" date="2026-11-29T11:30:00+03:00">
  <rate code="RUB" value="1">
    <name>Российский рубль</name>
  </rate>
  <rate code="USD" value="82.2732">
    <name>Доллар США</name>
  </rate>
</currencyRates>
```

Кэш (`rates_cache.json`) содержит те же поля плюс `savedAt`:

```json
{ "savedAt": "2026-11-29T12:40:00", "table": { "...": "..." } }
```

## Сравнение форматов (реальный прогон)

| Формат | Размер, байт | Запись, мс | Чтение, мс |
|---|---|---|---|
| JSON | 7133 | 2.83 | 0.075 |
| XML | 5084 | 2.55 | 0.124 |

Курсы ЦБ РФ, 55 валют. Excel-подобная таблица строится в окне кнопкой «Сравнить форматы»;
время чтения — среднее за 200 прогонов. JSON пишется с отступами (`Indented`), XML —
с атрибутами `code` и `value`. Поэтому XML получается компактнее, а JSON разбирается
быстрее; выбор формата определяется задачей, а не только размером.

## Пример журнала

```
[INIT] приложение запущено, каталог данных: ...\Лабораторная 14\currency-converter\data
[NET] источник курсов: https://www.cbr-xml-daily.ru/daily_json.js
[CACHE] кэш устарел: возраст 3 ч 12 мин (срок давности 3600 с)
[NET] GET https://www.cbr-xml-daily.ru/daily_json.js
[CACHE] курсы сохранены: ...\data\rates_cache.json
[DATA] получено 55 валют, источник: ЦБ РФ (cbr-xml-daily.ru)
[COMPARE] JSON: 7133 байт, запись 2.83 мс, чтение 0.075 мс
[COMPARE] XML: 5084 байт, запись 2.55 мс, чтение 0.124 мс
[IMPORT] ошибка формата: Повреждённый XML: Opening and ending tag mismatch. (строка 3, столбец 64).
[EXPORT] XML: 5084 байт за 3.05 мс → ...\data\exports\currency_rates.xml
[IMPORT] загружено 55 курсов из exports\currency_rates.xml (XML)
[IMPORT] ошибка формата: Повреждённый JSON: invalid termination by number (смещение 188 байт).
[IMPORT] файл не найден: exports\absent_rates.xml
```

## Обработка ошибок

* **Повреждённый JSON** — `QJsonParseError` с текстом и смещением в байтах.
* **Повреждённый XML** — `QXmlStreamReader::errorString()` с номером строки и столбца.
* **Не тот формат** — проверяются поле `format`, версия, тип `rates`, коды и курсы.
* **Отсутствующий файл** — отдельное сообщение с путём; импорт не меняет таблицу.
* **Пустой файл / неизвестный формат** — сообщение до попытки разбора.
* **Нет сети / таймаут / ошибка API** — статус, журнал и переход на встроенные курсы.
* **Недоступный каталог данных** — fallback на `data/` рядом с исполняемым файлом.

## Структура проекта

```
currency-converter/
├── .gitignore
├── README.md
├── currency-converter.pro
├── main.cpp
├── ratetable.h / ratetable.cpp        модель курсов и сериализация JSON/XML
├── ratecache.h / ratecache.cpp        JSON-кэш, срок давности, QStandardPaths
├── rateprovider.h / rateprovider.cpp  встроенный резервный справочник
├── rateclient.h / rateclient.cpp      HTTP-клиент ЦБ РФ
└── mainwindow.h / mainwindow.cpp      окно, конвертер, экспорт/импорт, сравнение
```

## Замечания

* `RateTable` не знает о виджетах: окно получает готовую модель, поэтому сериализацию
  и проверку формата можно использовать в консольной утилите.
* Кэш пишется через `QSaveFile`: оборванная запись не портит предыдущий файл.
* JSON разбирается целиком в дерево (`QJsonDocument`), XML — потоково
  (`QXmlStreamReader`): второй подход не держит документ в памяти целиком.
* Импорт определяет формат по первому значимому символу (`{` или `<`), поэтому файл
  с «неправильным» расширением всё равно читается, если содержимое корректно.
* Курсы ЦБ РФ — официальные; встроенный справочник демонстрационный и явно помечен
  в интерфейсе.
