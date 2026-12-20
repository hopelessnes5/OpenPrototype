# OpenPrototype

Реконструкция подсистем рендера **Prototype (2009)** по бинарникам: читаемые
C++-модели функций `prototypeenginef.dll` с проверкой по инструкциям и
SDK-заготовка паттерн-хуков. Модели пока не внедряются в игру; цель — дойти от
псевдокода к читаемому C++ и исследовать возможности подключения по сигнатурам.

[Карта проекта](docs/PROJECT_MAP.md) · [Исследование света](docs/LIGHT_PIPELINE_RESEARCH.ru.md) · [Хуки по паттернам и SDK](docs/HOOK_PATTERNS.md) · [Другие проекты](docs/RELATED_PROJECTS.ru.md)

## Реестр исследованных адресов

[![Карта исследованных адресов рендера по подсистемам](docs/progress-export/openprototype/map.svg)](docs/progress-export/openprototype/map.svg)

[Реестр](docs/progress/functions.json) · [История по дням](docs/progress-export/openprototype/history.html) · [Данные JSON](docs/progress-export/openprototype/history.json)

Одна ячейка соответствует одной записи реестра, включая диапазоны адресов.
Реестр ведётся вручную по моделям и материалам исследования. Доля на карте
показывает, для какой части этих записей подготовлены отдельные модели.

- Зелёный (`model`) — есть читаемая модель C++ и тест.
- Синий (`covered`) — логика уже представлена внутри другой модели.
- Серый (`planned`) — есть материалы исследования, отдельной модели пока нет.

В числитель входит только `model`. Подключение моделей к игре по сигнатурам
остаётся отдельным этапом. [SDK](docs/HOOK_PATTERNS.md) пока разрешает сигнатуры только офлайн.

После изменения реестра и после коммита запускайте `rtk python -B tools/export_openprototype.py`
из корня проекта. Карта показывает рабочий реестр, а история использует последний
коммит каждого дня UTC по цепочке первых родителей. Пять архивных точек по прежней
методике evidence приведены отдельно. Для локального просмотра откройте
`docs/progress-export/index.html`. Сохраните маркер `progress-portal-v1.txt` в папке экспорта.

[Прежняя карта](docs/progress.svg) обновляется командой `rtk python -B tools/progress_map.py`.
Сохранена и [прежняя страница истории](https://hopelessnes5.github.io/OpenPrototype/history.html).

## Проверка моделей

Из корня в PowerShell запустите `.\research\renderer\tests\run_tests.cmd`. Скрипт использует Visual Studio 2022 Community с C++ и vcvars64.bat. Полный прогон включает 22 теста рендера, один тест запуска EXE и один тест сканера SDK. При первой ошибке сборки или выполнения скрипт завершается с ненулевым кодом.

## Навигация по коду

| Раздел | Что разобрано |
| --- | --- |
| [Запуск EXE](docs/EXE_STARTUP_RESEARCH.ru.md) | Загрузка DLL, шесть экспортов и читаемая [модель](research/exe/startup.cpp) с тестом |
| [Тип света](research/renderer/light_type_origin.ru.md) | Чтение из потока, конструктор и ветвление по +0x18C |
| [Жизненный цикл света](docs/LIGHT_LIFECYCLE.ru.md) | От потока и конструктора до отбора и шейдеров |
| [Карта проекта](docs/PROJECT_MAP.md) | Структура репозитория, поток света/камеры, границы применимости |
| [Свет: отбор и сортировка](docs/LIGHT_PIPELINE_RESEARCH.ru.md) | `LightSelection::Fill`, `CollectLights`, драйвер кадра, конус прожектора |
| [Камера и видимость](docs/LIGHT_PIPELINE_RESEARCH.ru.md) | `render_main_view`, создание view, frustum-worker |
| [Камера и координаты](docs/CAMERA_COORDINATES.ru.md) | подтверждённые матрицы/plane, границы проекции и синхронизации кадра |
| [Загрузка констант и шейдеры](docs/LIGHT_PIPELINE_RESEARCH.ru.md) | Vertex lights, pddi batch/upload, шейдерные константы, spot-ветка, матрицы |
| [Анимация и загрузка свойств](docs/LIGHT_PIPELINE_RESEARCH.ru.md) | Оба контроллера света, dispatch загрузчика, inventory и текстуры |
| [Хуки по паттернам](docs/HOOK_PATTERNS.md) | Контракт SDK: уникальная сигнатура, валидация CALL, layout, трамплины |
| [Другие проекты](docs/RELATED_PROJECTS.ru.md) | Внешние реконструкции и их роль гипотез |

## Совместимость

Адреса рендера относятся к `prototypeenginef.dll` D331 (SHA-256
`d331be205bdde99897952ee88261ab7e63c5c65e36a4660e2a367886a3537071`), image
base `0x10000000`. Другие сборки отдельно не проверялись. Прохождение
модельных тестов подтверждает только их сценарии; поведение в игре требует
отдельных проверок. Локальные базы Ghidra/REA лежат в `analysis/` и в Git не
входят.
