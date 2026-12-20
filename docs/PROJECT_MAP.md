# Карта проекта OpenPrototype

Карта репозитория по текущим исходникам и evidence. Модели в
`research/renderer/` — исследовательские C++-модели: они не внедряются в игру
и не являются ABI-оверлеями. SDK в `sdk/` — заготовка сканера сигнатур;
хуки в процесс пока не ставятся (см. [HOOK_PATTERNS.md](HOOK_PATTERNS.md)).

Адреса в таблице моделей относятся к `prototypeenginef.dll` D331 (SHA-256
`d331be205bdde99897952ee88261ab7e63c5c65e36a4660e2a367886a3537071`),
image base `0x10000000`.

## Структура репозитория

| Путь | Роль |
| --- | --- |
| `research/renderer/*.cpp` | Читаемые C++-модели блоков рендера (по одной теме на файл). |
| `research/renderer/evidence/` | Псевдокод (`*.txt`) и инструкции (`*_asm.txt`), выгруженные из локального Ghidra-проекта. |
| `research/renderer/tests/` | Тесты моделей; `run_tests.cmd` собирает и запускает всё через MSVC. |
| `research/renderer/scripts/` | Скрипты Ghidra в Git — `ExportInstructionRanges.java`, `FindInstructionText.java`. |
| `sdk/include/openprototype/` | SDK-заготовка: `pattern_scan.hpp` (уникальное совпадение сигнатуры), `engine_layout.hpp` (RVA-контракт). |
| `sdk/tests/` | Офлайн-тест сканера на синтетическом образе. |
| [Карта](coverage/map.svg) и [история](coverage/history.html) | Связь адресов DLL с моделями, наличие тестов и отдельный учёт EXE. [Правила](../tools/coverage/measure.py). |
| `analysis/` | Локальные Ghidra/REA базы и журналы; в Git не входит, переносится отдельно. |
| `docs/LIGHT_PIPELINE_RESEARCH.ru.md` | Рабочий журнал: наблюдения, модели, открытые вопросы. |

## Поток света и камеры (модели)

```text
PassContext ──► render_main_view (0x10754D50)
                    │  выбранный объект вида ctx+8/+4: глаз +0xC0..+0xC8 и 6 float4;
                    │  отдельный владелец view-slot из holder+0xD8
                    ▼
              create view (0x10728E30) ──► 8 слотов записей
PassContext ──► GetLightingScene (0x10710B10: *(scene+0xE0))
                    ▼
              CollectLights (0x10756630 / 0x107565C0)
                    │  фильтр байта +0x158 через 0x107582C0
                    ▼
              LightSelection::Fill (0x10718B30)
                    │  active: spot + unlimited ambient/directional, затем point
                    │  vertex: cheap point, сортировка по расстоянию (std::sort)
                    ▼
        ┌───────────┴───────────┐
        ▼                       ▼
 UploadVertexLights       pddi batch (0x10766470)
 (0x10718170/0x10717C60)  └─► upload (0x1076B040): 4 float4-константы
        │                       ▲
        │              коэф. конуса (0x10758D10)
        ▼
 Shader constants (0x107A7400): цвет ×factor, позиция, направление,
   обратные значения, флаги типа, spot-ветка, матрицы (0x107CF1D0 и др.)
Кадр: light_frame_driver (0x1076E5C0) вызывает Fill, условную подготовку
и обход списка контекста. Видимость (0x107283A0) — отдельный worker по
битовым маскам. Загрузка (0x10B9ACD0) — производитель полей света.
```

## Файлы моделей

| Файл | Адреса | Что воспроизводит |
| --- | --- | --- |
| [light_ctor.cpp](../research/renderer/light_ctor.cpp) | `0x1075AFB0` | Инициализация полей и ветви по [типу света](../research/renderer/light_type_origin.ru.md). |
| `light_fields.cpp` | `0x107582D0`, `0x10758310/350`, `0x107583C0/410`, `0x107584F0` | Setters полей Light и маски `+0x174`. |
| `light_collection.cpp` | `0x10718B30` (ранняя схема) | Три списка и сортировка малых диапазонов. |
| `light_selection.cpp` | `0x10718B30`, `0x10718A00`→`std::sort` | Два прохода сбора с общей ёмкостью, возврат второй фазы, затем Fill и сортировка. |
| `vertex_lights.cpp` | `0x10718170`, `0x10717C60`; масштабы `0x10717990/D0` | Загрузка 5 вершинных констант, `w = 1/(range²)`. |
| `camera_view.cpp` | `0x10754D50`, `0x10728E30`, `0x10710B40` | Источник глаза и плоскостей, отдельный владелец слота, условное копирование через callback. |
| `visibility_frustum.cpp` | `0x107283A0` | Frustum-тест по маскам, box, плоскостям. |
| `collect_lights.cpp` | `0x107565C0`, `0x10756630`, `0x107582C0` | Два прохода сбора кандидатов. |
| `spot_cone.cpp` | `0x10758D10`, `0x10758B20/B50` | Коэффициенты конуса при бите `0x20`. |
| `light_frame_driver.cpp` | `0x1076E5C0/A0`, `0x10754690`, `0x10717920` | Покадровый порядок вызовов. |
| `light_animation.cpp` | `0x107B2FD0` | Dispatch по шести парам меток. |
| `light_blend_controller.cpp` | `0x107B3320` | Взвешенное накопление и clamp цвета. |
| `light_loader.cpp` | `0x10B9ACD0` (dispatch) | Теги `0x13001..0x13012`, вложенные подциклы. |
| `inventory_texture.cpp` | `0x1060B260/8A0/8E0/BAE0/BA90` | Inventory-кадры, загрузка текстуры. |
| `userdata_assignment.cpp` | `0x10758BE0`, `0x10758C10/C30` | AddRef/Release при замене user data. |
| `pddi_light_batch.cpp` | `0x10766470` | Отбор spot (≤64), группы по 3. |
| `pddi_light_upload.cpp` | `0x1076B040` | Четыре float4-константы источника. |
| `shader_light_constants.cpp` | `0x107A7400` (часть 1) | Разделение цвета, позиция, флаги типа. |
| `shader_spot_tail.cpp` | `0x107A7400` (spot) | Углы, cos/sin, shadow-слово. |
| `shader_matrix_build.cpp` | `0x107CF1D0/F1F0`, `0x107CEC80`, `0x107CF240` | Маленькие matrix-helper-ы. |

## Evidence

- `*_asm.txt` — инструкции (проверка смещений); проверяйте также `*-asm.txt`. В `light_ctor_rea.txt` собраны материалы REA.
- `light-getters-asm.txt` — сырые байты геттеров и статических float, прочитаны из DLL read-only.
- Полные Ghidra-базы лежат локально в `analysis/ghidra/` и в репозиторий не входят.

## Историческая конфигурация анализа REA 7.2.0

- Установлен из `F:\rea-rea-agents-7.2.0.zip` в `F:\Tools\rea-rea-agents-7.2.0`
  (`npm ci` + `build:cached`, Node 24), зарегистрирован в OpenCode
  (`opencode.json` → `scripts\rea.mjs`), `rea doctor`: opencode aligned,
  Ghidra 12.2 healthy. Старый 7.1.0 оставлен для отката, на момент выгрузки использовался MCP 7.2.0.
- Инструкции REA, которые применяем: по псевдокоду без отладочной информации
  фиксировать layout типами (`define_native_data_types`) и прототипом, а
  имена полей считать гипотезой (`signature_source: user_defined`) и сверять
  каждое смещение с инструкциями. На Windows P0 мутации базы не допускаются,
  а существующий Ghidra-проект REA на Windows не открывает — поэтому
  REA-анализ идёт ephemeral-импортом с поднятым `ghidra.startup_timeout_ms`;
  готовые evidence лежат в `research/renderer/evidence/`.
- REA уже использовался раньше: `analysis/rea/prototypeenginef-rea-evidence.json`
  (инвентарь: импорты/строки/процедуры, без фунционных досье).

## Границы

- Модель + тест ≠ хук в игре и ≠ подтверждённый runtime-результат.
- Имена полей/слотов/тегов местами — внешние гипотезы; в файлах моделей они помечены.
- SDK пока только разрешает сигнатуры офлайн; установка detour не реализована.


### Light field copy 0x1075A7A0

The bounded model in research/renderer/light_decay_copy.cpp and its test reproduce four word copies, a cleared destination slot, and a call to helper 0x10715B70. Original instructions for the helper are saved in research/renderer/evidence/func_10715b70_asm.txt. Concrete field types remain unconfirmed.

### Spot-light shadow state 0x107A8E20

`research/renderer/shadow_state.cpp` models the confirmed cache and branch behavior of `FUN_107A8E20` from `research/renderer/evidence/shader_constant_upload.txt`; helper calls remain opaque. The external `prototype_decomp` project names it `LightingInputs::SetSpotLight` but provides only a declaration. `shadow_state_test.cpp` checks selected state transitions. This is a static bounded model, not runtime validation.
