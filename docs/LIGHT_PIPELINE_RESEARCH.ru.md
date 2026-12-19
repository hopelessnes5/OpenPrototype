# Исследование светового конвейера Prototype

Рабочий журнал реконструкции, а не спецификация оригинального исходного кода.
Адреса ниже относятся только к `prototypeenginef.dll` D331, SHA-256
`d331be205bdde99897952ee88261ab7e63c5c65e36a4660e2a367886a3537071`,
с базой образа `0x10000000`. Первичный анализ DLL в Ghidra неполон;
статический псевдокод не показывает, какие ветви выполнялись в игре.
Исходный вывод: [light-sort.txt](../research/renderer/evidence/light-sort.txt)
и [light-helpers.txt](../research/renderer/evidence/light-helpers.txt).
Читаемая модель: [light_collection.cpp](../research/renderer/light_collection.cpp).

## Как читать журнал

[Разбор загрузчика и конструктора](../research/renderer/light_type_origin.ru.md) связывает входное слово с полем `+0x18C`. Для сравнения поведения двух фаз сбора см. [тест отбора](../research/renderer/tests/light_selection_test.cpp) и [тест сбора](../research/renderer/tests/collect_lights_test.cpp). Выводы тестов ниже относятся к этапам добавления моделей. Полный текущий состав задаёт [run_tests.cmd](../research/renderer/tests/run_tests.cmd).

## Что наблюдается в двоичном коде

В `0x10718B30` сбрасываются концы трёх массивов указателей объекта
по смещениям `+0x08`, `+0x18`, `+0x28`; начала находятся
соответственно по `+0x04`, `+0x14`, `+0x24`. Два вызова заполняют
первый массив. Затем функция проходит его, проверяя у каждого объекта
32-битное поле `+0x18C`: в один выходной массив добавляются записи со
значением 4 и некоторые записи со значением 1 или 2, затем записи со
значением 3. Отдельно формируется другой массив записей со значением 3,
условно отбираемых через `LightUserData` / `ProtoLightUserData`.
Для последнего массива вычисляются расстояния от тройки координат,
полученной через `0x10758340`, до тройки из входного контекста;
вызов `0x10718AF0` обрабатывает пары указатель/расстояние перед тем,
как указатели снова записываются в массив. Назначение вспомогательных
функций и порядок сортировки необходимо подтвердить отдельно.

Точечная выгрузка уточняет: `0x10758340` возвращает адрес `light+0xD8`;
`0x107582A0` читает указатель `light+0x210`; `0x107584D0` возвращает
`light+0x108`, а `0x10758B10` разыменовывает полученный адрес; все четыре
геттера теперь подтверждены [сырыми байтами](../research/renderer/evidence/light-getters-asm.txt),
прочитанными из DLL в режиме только для чтения. Функции
`0x107565C0` и `0x10756630` перебирают два массива объекта и используют
`0x107582C0`, которая читает байт `light+0x158`, как условие добавления.
В [инструкциях x86](../research/renderer/evidence/light-collection-asm.txt)
видно, что в `0x107584D0` и `0x107582A0` передаётся именно текущий объект
света через ECX. При заполнении первого массива исходный указатель для
`0x10710B10` читается из `context+0x0C`; сама функция — маленький геттер:
по инструкциям она возвращает `*(*(context+0xC) + 0xE0)`, то есть
`Scene::GetLightingScene()`. Результат передаётся как this в `0x10756630`,
а адрес первого массива — как аргумент; именно `0x10756630`, а не
`0x10710B10`, заполняет список кандидатов. Назначение контекста и владельца
исходных массивов ещё требует проверки.
Дизассемблировка обоих обходов сохранена в
[light-list-asm.txt](../research/renderer/evidence/light-list-asm.txt).
Первый проход читает диапазон владельца `+0x18/+0x1C`, второй —
`+0x08/+0x0C`; оба добавляют только записи с ненулевым байтом
`+0x158`, ограничены вместимостью выходного массива и не устраняют
повторяющиеся указатели. Смысл этого байта и происхождение двух исходных
диапазонов по-прежнему не установлены.

### Проверка фильтра кандидатов по `+0x158`

Повторно выгружены инструкции из сохранённой базы для геттера
`0x107582C0`, первого прохода `0x107565C0` и объединяющего
`0x10756630`; полный короткий листинг:
[light_158_collection_asm.txt](../research/renderer/evidence/light_158_collection_asm.txt).
Экспорт ограничен этими диапазонами и выполнен с `-readOnly -noanalysis`.

`0x107582C0` читает байт `this+0x158` и возвращает его
(`0x107582C0..0x107582C6`). `0x107565C0` обходит указатели из диапазона
владельца `+0x18..+0x1C` с шагом 4 байта, вызывает геттер для каждого объекта
и пропускает записи с нулевым флагом. `0x10756630` сначала вызывает этот
проход, затем тем же способом обходит диапазон `+0x08..+0x0C`. Ненулевой
флаг разрешает добавление указателя в выходной `LightList`; дубликаты не
сравниваются. При достижении конца выходного буфера запись не производится,
и функция сразу возвращает текущую заполненность буфера (разность end-begin,
делённую на 4), а не число оставшихся подходящих источников. Если буфер не
переполнен, возвращается число добавленных проходом записей.

После сверки `collect_candidate_lights()` в `light_selection.cpp` уточнён:
проходы теперь ограничивают запись ёмкостью `LightList`, останавливаются при
первом подходящем источнике после заполнения и сохраняют наблюдаемое значение
возврата второго прохода (`0x10756630`). Пограничные ёмкости, два входных
диапазона и ненулевые/нулевые записи проверяются в
`tests/light_selection_test.cpp`. Эти инструкции подтверждают только
предикат «байт ненулевой» и механизм вставки, но не семантику флага,
происхождение исходных диапазонов или runtime-поведение.

Точечный поиск инструкций в интервале `0x10700000..0x10800000` и проверка
кандидатов обнаружили setter `0x107582B0`, записывающий переданный байт
по `+0x158`, а также три функции, устанавливающие таблицу виртуальных
функций `pure3d::Light`: `0x1075A900` и `0x1075AFB0` инициализируют
этот байт единицей, `0x1075AC10` копирует его из исходного объекта.
В вызывающих функциях setter принимает также значение, полученное из данных
или вычисленное условием. Это подтверждает изменяемость байта, но не
исчерпывающую семантику включения света в рендер.
Материалы: [поиск](../research/renderer/evidence/light-158-instructions.txt),
[setter и функции объектов](../research/renderer/evidence/light-state-functions.txt),
[вызывающие функции](../research/renderer/evidence/light-state-callers.txt).
Поиск покрывает только уже распознанные инструкции указанного диапазона и не
доказывает отсутствие других записей в бинарнике.

## Конструктор `0x1075AFB0` (REA 7.2.0)

По свежему REA-бандлу `ev_eb3bde2af4ac2dc8ccc582f6d2910668a64999b18adbc6550c4ca98910a90a20`
(`analyze_function`, `0x1075afb0`, `prototypeenginef.dll` D331) собрана читаемая
модель инициализации полей конструктора:
[light_ctor.cpp](../research/renderer/light_ctor.cpp). Извлечённые псевдокод/вызовы REA:
[evidence/light_ctor_rea.txt](../research/renderer/evidence/light_ctor_rea.txt).

Конструктор (`__thiscall(this, light_type)`) вызывает базовый конструктор
`FUN_1072d4b0` и конструктор decay-члена `FUN_10758ac0` (`ECX=this+0x108`),
затем заполняет наблюдаемые поля (+0x10/+0x14/+0x18 нули, цвет +0xC8..+0xD4
из packed `DAT_111bba24` со шкалой `DAT_10d98924`, векторы/флаги/диапазоны,
тип +0x18C, user-data +0x210/word+0x214/byte+0x216 и т.д.), применяет
type-specific хвост для 0x120/0x124/0x128 (типы 2/3/4/default) и вызывает
`FUN_10758b00(0)` + `FUN_10758a40()`. Внутренности base/decay/финализации
не моделируются (инъецируются как сервисные шаги).

Caveat REA-импорта: `analysis_options.disabled_analyzers` содержит
`Decompiler Switch Analysis` (`analyzer_preset` =
`ghidra-default+disabled:Decompiler Switch Analysis`) — покрытие восстановления
switch/control-flow может быть неполным. Это ограничение профиля импорта;
для данной записи REA `native_value_flow.truncated=false`,
`limits_reached=[]`, таймаут декомпиляции не сообщён. REA-псевдокод совпал
по наблюдаемой семантике с прежним извлечением
`light-state-functions.txt` (FUN_1075afb0), но REA инлайнил числовые литералы
глобалов (DAT_10d98924/10d946e0/10d94cc4/...), тогда как старый Ghidra-экспорт
сохранил имена DAT_*; контроль по дизассемблерному фасету и чтению DLL
подтвердил те же значения.

Тест: [light_ctor_test.cpp](../research/renderer/tests/light_ctor_test.cpp).

### Сверка конструктора по инструкциям

Для закрытия пробела REA-псевдокода сохранён bounded Ghidra Listing диапазона
`0x1075AFB0..0x1075B30C` из существующего проекта `PrototypeEngine`:
[light_ctor_asm.txt](../research/renderer/evidence/light_ctor_asm.txt).
Экспорт выполнен с `-readOnly -noanalysis`; DLL — `prototypeenginef.dll`, image
base `0x10000000`. Проверен весь листинг функции; модель `light_ctor.cpp`
совпадает с инструкциями по смещениям, константам, вызовам и ветвлениям.

В частности, `0x1075AFD8..0x1075B031` загружает цветовые байты в `+0xC8`,
`+0xCC`, `+0xD0`, `+0xD4` и умножает их на `DAT_10D98924`; вызов
`0x10758AC0` получает `ECX=this+0x108` (`0x1075B089`, `0x1075B0A7`).
`0x1075B159..0x1075B281` инициализирует поля, включая `+0x174 = 0xFFFFFFFF`,
`+0x194 = 1`, нули в остатке массива `+0x194..+0x208`, тип `+0x18C`,
`+0x20C = 0xFFFFFFFF`, user data `+0x210 = 0`, `word +0x214 = 0xFFFF`,
`byte +0x216 = 0` и `+0x15C = 0`. Это также подтверждает размер `+0x214`
как 16 бит.

Ветвление по типу начинается в `0x1075B287`: тип 2 получает глобал
`DAT_10D94FF8` в `+0x120`, тип 3 — `DAT_10E5E7A8`; оба ставят `+0x124 = 0`.
Тип 4 получает `DAT_10DB8218`/`DAT_10DC240C` в `+0x120/+0x124` и идёт по
отдельному раннему возврату после `0x10758B00(0)` и `0x10758A40()`.
Для прочих значений устанавливаются `+0x120 = DAT_10E5E7A8`, `+0x124 = 0`,
`+0x128 = 1`. В общей ветви также вызываются `0x10758B00(0)` и
`0x10758A40()` (`0x1075B2EA..0x1075B30A`). Расхождений с проверенной частью
модели не найдено.

Граница проверки: Listing подтверждает инструкции и прямые обращения внутри
этой функции. Он не подтверждает семантические имена полей, смысл глобальных
констант, поведение вызываемых функций или runtime-результат в игре; внутренние
шаги base/decay/финализации остаются вне модели.

## Цепочка классификации света `0x10B9ACEC..0x10B9AECE`

Добавлена [модель](../research/renderer/light_classification.cpp), которая
соединяет чтение имени и type-word из потока, mapping `1→3`, `2→2`, `3→4`,
иначе `1`, выделение `0x228` и вызов конструктора `0x1075AFB0`, затем поля
`+0x158`, `+0xD4` и user data до потребителей в отборе и vertex upload.
Использованы только собственные evidence: `light_type_loader_head_asm.txt`,
`light_ctor_asm.txt`, `light-collection-asm.txt`, `vertex_lights.txt`.
Внешние названия типов (ambient/directional/point/spot), `cheap` и
`DecayRange::kind` помечены в модели как гипотезы; код использует позиционные
имена. [Тест](../research/renderer/tests/light_classification_test.cpp)
проверяет mapping, значения конструктора, фильтр `+0x158` и перенос цвета.
Прогон `research/renderer/tests/run_tests.cmd` завершается успешно, включая
`light_classification_test: PASS`.

## Методы изменения полей и возможная ошибка интенсивности

В [light-field-methods.txt](../research/renderer/evidence/light-field-methods.txt)
зафиксированы отдельные методы Light для исследованной DLL:

- `0x107582D0` копирует четыре 32-битные компоненты в `+0xC8..+0xD4`.
  Загрузчик `0x10B9ACD0` формирует этот вектор из четырёх байтов упакованного
  цвета, причём компонент `+0xD4` берётся из старшего байта. Поэтому значение,
  называемое плагином `intensity`, имеет сильную связь с четвёртым компонентом
  цвета (вероятно alpha); это пока не доказывает, как оно используется во всех
  путях рендера или чем должно заменяться при передаче в Remix.
- `0x10758310` записывает три компонента в `+0xD8..+0xE0` и ставит маску
  `0x1E` в `+0x174`. `0x10758350` записывает `+0xE4..+0xEC` и
  устанавливает `0x1F`. Назначение битов не установлено.
- `0x107583C0` и `0x10758410` ограничивают вход снизу нулём и сверху разными
  глобальными значениями, записывают его в `+0x120` и `+0x124`, затем
  устанавливают маску `0x3E`. Содержимое глобальных границ требует проверки.
- `0x107584F0` записывает три слова в `+0x194..+0x19C`;
  `0x10758BE0` вызывает виртуальные методы на старом и новом значениях
  перед сохранением указателя. Это поведение управления ссылками, но точный
  контракт не доказан.

[Локальная C++ модель методов](../research/renderer/light_fields.cpp) и её
тест описывают перечисленные setters; `0x10758BE0` вынесен в отдельную
[модель назначения user data](../research/renderer/userdata_assignment.cpp).
Утверждение о полном восстановлении класса не делается.
Допущения о `uid` при чтении восьми байт с `+0x08` и множителе по
`userData+0x0C` не следуют из рассмотренных методов. Нужна проверка
потребителей этих значений до изменения плагина.

Точечная [выгрузка сортировки](../research/renderer/evidence/light-order-camera.txt)
показывает, что `0x10718A00` для диапазонов до 32 пар вызывает
`0x10718740`. По её псевдокоду и инструкциям эта ветвь упорядочивает
конечные расстояния по возрастанию и сохраняет порядок равных значений.
В C++ модели этот алгоритм воспроизведён отдельно; тест сверяет его с
`std::sort` на конечных значениях для диапазонов 0..32 пар.

Для больших диапазонов выгружены дополнительные тела в
[light-large-sort.txt](../research/renderer/evidence/light-large-sort.txt).
В них видны разбиение диапазона, выбор опорных элементов и резервная
обработка через кучу; конечный порядок равных ключей и точная обработка NaN
этим ещё не установлены. Внешняя реконструкция
[prototype_decomp](https://github.com/Arefaris/prototype_decomp) для той же
DLL D331 сопоставила адреса с шаблонами VC8 STL: `0x10718AF0` —
`std::sort<LightDistance*>`, `0x10718A00` — `std::_Sort`, `0x10718740` —
`std::_Insertion_sort1`, `0x10718290` и `0x10718970` —
`std::_Make_heap` / `std::_Sort_heap`, `0x10718000` и `0x10718200` —
`std::_Med3` / `std::_Median`, `0x10718390` — `std::_Unguarded_partition`,
`0x10717BB0` — `std::_Push_heap`. Это объясняет наблюдаемую структуру и
позволяет моделировать вызов как `std::sort`, но для нашей DLL это пока
сопоставление по адресам, а не проверка всех инструкций и ветвей.

Это подтверждает разделение записей на несколько наборов, но не доказывает,
что каждый объект в первом наборе становится видимым источником, или что
значение поля `+0x18C` достаточно для определения назначения света.

## Читаемая модель `LightSelection::Fill`

Добавлена [C++ модель](../research/renderer/light_selection.cpp) функции
`0x10718B30` и её сортировки. Она собирает кандидатов через `CollectLights`
(два исходных диапазона, фильтр байта `+0x158`), затем формирует активный
список из прожекторов и ambient/directional источников без ограничения
дальности, после чего
добавляет точечные источники; третий список содержит «дешёвые» точечные
источники, упорядоченные по расстоянию до глаза камеры. Три списка и
временный массив пар имеют предполагаемую ёмкость 1024: она следует из
`0x10718830` и размера буфера 8192 байт, но в псевдокоде есть предупреждение
`alloca`, поэтому граница не проверена по инструкциям. Код не копировался: модель
написана заново по псевдокоду и инструкциям, а имена полей заимствованы как
гипотезы из внешней реконструкции `prototype_decomp` (тот же SHA-256 DLL).
Там же указаны значения типа `+0x18C` (1 — ambient, 2 — directional,
3 — point, 4 — spot), `+0x108` как `DecayRange::kind` и `cheap` в
`ProtoLightUserData+0x18`. Для нашей DLL эти соответствия ещё требуют
проверки по конструкторам и потребителям.

Одну и ту же функцию `0x10718B30` описывают две модели: более ранняя
[light_collection.cpp](../research/renderer/light_collection.cpp) сохраняет
схему трёх списков и отдельную модель сортировки малых диапазонов, а
`light_selection.cpp` даёт уточнённую модель отбора. Их локальные структуры
несовместимы и не должны включаться в один модуль. Все модели включают `.cpp`
непосредственно, чтобы тесты собирались без отдельного build-скрипта; это
приём исследовательского прототипа, а не образец для рабочего кода.

Тесты: [light_selection_test.cpp](../research/renderer/tests/light_selection_test.cpp)
проверяет состав списков, порядок по расстоянию, ёмкости и дубликаты;
[light_sort_equivalence_test.cpp](../research/renderer/tests/light_sort_equivalence_test.cpp)
сравнивает восстановленную сортировку малых диапазонов с `std::sort`.
Оба файла собраны MSVC (vcvars64, `/EHsc /W3`) и выполнены без ошибок;
все двадцать тестов каталога запускаются сценарием
[tests/run_tests.cmd](../research/renderer/tests/run_tests.cmd) (21 модельный тест + sdk-паттерн-скан; см. список в `run_tests.cmd`).
Результат остаётся моделью поведения исходника, а не доказательством
видимости источников в Remix.

## Загрузка вершинных источников

Из нашего Ghidra-проекта выгружен псевдокод
[`0x10718170` и `0x10717C60`](../research/renderer/evidence/vertex_lights.txt),
а также [вспомогательные функции масштаба](../research/renderer/evidence/vertex_light_scales.txt)
`0x10717990`, `0x107179D0` и `0x10717950`. По ним написана
[читаемая модель](../research/renderer/vertex_lights.cpp) `UploadVertexLights`
и `UploadLight`: все пять аппаратных слотов сначала очищаются, затем при
ненулевом режиме выбора загружается не более пяти ближайших источников.
Четвёртая компонента позиции равна `1/(range*range)` для источника с
ограничением дальности и значению `DAT_10E5BC50` без ограничения; цвет
равен `rgb * intensity * scale`, где `scale` берётся из `+0xC` в режиме 0,
из `+0x8` в режиме 1 и из `DAT_10D946E0` при отсутствии user data. Та же
глобальная константа используется как альфа цвета. Каждая запись константы
устанавливает бит `0x10` в слове состояния pddi. Численные значения двух
глобалов из DLL не читались и передаются в модель параметрами.

[Тест](../research/renderer/tests/vertex_lights_test.cpp) проверяет очистку
слотов, расчёт затухания и цвета, оба режима масштаба, режим выключенного
выбора и ограничение в пять источников. Вывод на этом этапе
`research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
```

Это по-прежнему модель поведения по псевдокоду, а не проверка конкретной
игровой сборки или результата в Remix.

## Камера и создание view

Выгружены [псевдокод `0x10754D50`, `0x10728E30`, `0x10710B40`](../research/renderer/evidence/camera_view.txt)
и [инструкции для этих адресов](../research/renderer/evidence/camera_view_asm.txt).
Инструкции подтверждают, что положение глаза читается из `+0xC0/+0xC4/+0xC8`
(`MOVSS` по `0x10754DE3`, `0x10754DEB`, `0x10754DF3`), что источник
берётся из `context+8`, а при нуле — из `context+4`. Шесть вызовов
`0x106DCC00` передают ID `0x10, 0x20, 8, 4, 1, 2` и отдельные выходные
буферы размером 16 байт; данный вызов `0x10728E30` передаёт count=6 и
переносит шесть записей по 16 байт. Сам helper принимает count как аргумент;
модель ограничена наблюдаемой формой этого caller и хранит элементы как
`float4`, не как матрицы 4x4.
В дополнительном [инструкционном экспорте](../research/renderer/evidence/camera_helpers_asm.txt)
тело `0x106DCC00` подтверждает вызов `0x106DCA40(this, side, out)`, затем
`0x107D8E10(out, this+0x90)`; ветви `0x106DCA40` записывают нормаль и `d`
для стороны, а `0x107D8D50` использует компоненты нормали, `d` и строку
переноса матрицы для вычисления преобразованной плоскости
([зависимые инструкции](../research/renderer/evidence/camera_plane_math_asm.txt),
`0x107D8D50–0x107D8DFE`). Выходные `float4` поэтому
получаются из выбранного `context+8/+4` объекта. Отдельный владелец view-slot,
возвращаемый `0x10710B40`, используется для записи view, не как источник этих
шести значений. Стороннее имя `pure3d::Camera::GetWorldPlane` согласуется с
инструкциями, но остаётся внешней гипотезой о символе/типе. По этому материалу написана
[модель](../research/renderer/camera_view.cpp) `render_main_view` и создания
записи view: шесть `float4` с ID `0x10, 0x20, 8, 4, 1, 2`, восемь слотов,
возврат `0xFFFFFFFF` при отсутствии свободного слота, запись глаза и
метаданных, установка флага готовности. ID — side masks из `0x106DCA40`;
словам метаданных здесь даны нейтральные имена по смещениям.

[Тест](../research/renderer/tests/camera_view_test.cpp) проверяет выбор
источника, перенос глаза и шести `float4`, вызов bitset-copy callback,
заполнение восьми
слотов и поведение при переполнении. Уточнение модели: при ненулевом
булевом параметре инструкции передают в `0x1060F670` `ECX = holder+0x88`
и аргумент `holder+0x58` (`camera_view_asm.txt`, `0x10754D6E–0x10754D78`).
Тело `0x1060F670` копирует `*(uint32_t*)this >> 3` байт от указателя
`arg+0x8` в указатель `this+0x8`
([экспорт](../research/renderer/evidence/camera_helpers_asm.txt),
`0x1060F670–0x1060F68A`), имя `BitSet::CopyFrom` взято из внешней реконструкции и остаётся гипотезой.
Модельный callback получает оба адреса, но не выдумывает layout объектов bitset.
Предусловие вызова — ненулевой выбранный источник. При пустом `context+8` код разыменовывает запасной указатель из `context+4`.
Стороннее имя класса не доказывает точное исходное имя, а layout bitset не
моделируется. Элементы записей описаны типом `float4`, не матрицами. Полный прогон
`research/renderer/tests/run_tests.cmd` завершился
с кодом 0; `git diff --check` ошибок не дал. Вывод на этом этапе
`research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
```

Как и предыдущие модели, это реконструкция по статическому псевдокоду; она
не подтверждает, что runtime принял корректную камеру.

## CollectLights `0x107565C0` / `0x10756630`

Свежие [псевдокод](../research/renderer/evidence/collect_lights.txt) и
[инструкции](../research/renderer/evidence/collect_lights_asm.txt) подтверждают:
первый проход читает диапазон владельца `+0x18/+0x1C`, второй — `+0x08/+0x0C`;
оба проверяют байт света `+0x158` через `0x107582C0` и добавляют указатель в
выходной заголовок `begin/end/capacity` по `+0/+4/+8`. При заполненном массиве
функция немедленно возвращает текущее число записей `(end-begin)>>2`.
`0x10756630` сама вызывает первый проход, поэтому её возвращаемое значение
относится только ко второму. Повторяющиеся указатели не удаляются.

[Модель](../research/renderer/collect_lights.cpp) воспроизводит оба прохода и
эти правила возврата; [тест](../research/renderer/tests/collect_lights_test.cpp)
проверяет фильтр по `+0x158`, порядок двух источников, дубликаты, ограничение
ёмкости и пустые входы. Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
```

## Коэффициенты конуса прожектора `0x10758D10`

[Псевдокод](../research/renderer/evidence/spot_cone.txt) и
[инструкции](../research/renderer/evidence/spot_cone_asm.txt) функции
`0x10758D10` показывают, что пересчёт идёт только при бите `0x20` в слове
`+0x174`. Инструкции снимают неопределённость псевдокода: оба вызова
decay-геттеров получают `ECX = light+0x108`; `0x10758B20` возвращает вторую
величину диапазона, `0x10758B50` — основную. Пересчитываются четыре floats
по `+0x218`, `+0x21C`, `+0x220` и `+0x224`, после чего бит `0x20` сбрасывается.
Поэтому [модель](../research/renderer/spot_cone.cpp) принимает значения `+0x120`
и `+0x124` из уже смоделированных setters, объект decay и четыре глобала;
их статические значения теперь зафиксированы в
[light-getters-asm.txt](../research/renderer/evidence/light-getters-asm.txt),
но значения во время игры не проверялись. Независимая проверка по инструкциям
также уточнила раскладку decay: `GetRange` (`0x10758B50`) читает `decay+8`, а
`0x10758B20` — `decay+4`; модель `DecayRange` исправлена соответственно, а
`kind==0` означает не «нет диапазона», а возврат значения по умолчанию 10000
из `DAT_111B9034`.
[Тест](../research/renderer/tests/spot_cone_test.cpp) проверяет формулы и
сброс грязного бита.

## Матричные хелперы шейдерного хвоста

Выгружены [псевдокод](../research/renderer/evidence/shader_matrix_build.txt) и
[инструкции](../research/renderer/evidence/shader_matrix_build_asm.txt) и
[продолжение](../research/renderer/evidence/shader_matrix_build_asm2.txt)
трёх helpers: `0x107CF1D0` пишет Vec3 по `+0x30/+0x34/+0x38`, `0x107CF1F0`
инициализирует 4x4-матрицу тремя значениями в индексах 0/5/10 и обнуляет
индексы 1/2/4/6/8/9, `0x107CEC80` строит поворот через x87 `FSINCOS`, а
`0x107CF240` — диагональный вариант. Инструкции подтвердили все адреса записи;
соответствие sin/cos конкретным слотам взято из псевдокода и помечено как
гипотеза из-за порядка x87-стека.

[Модель](../research/renderer/shader_matrix_build.cpp) и
[тест](../research/renderer/tests/shader_matrix_build_test.cpp) проверяют
запись вектора, все индексы матриц и отсутствие записи в индексы 3/7/11.
Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
light_loader_test: PASS
light_blend_controller_test: PASS
inventory_texture_test: PASS
userdata_assignment_test: PASS
pddi_light_upload_test: PASS
shader_light_constants_test: PASS
shader_spot_tail_test: PASS
shader_matrix_build_test: PASS
light_ctor_test: PASS
```

## Spot-ветка `0x107A7400`

Для хвоста шейдерной функции выгружены
[инструкции](../research/renderer/evidence/shader_spot_tail_asm2.txt); по
[псевдокоду](../research/renderer/evidence/shader_constant_upload.txt) восстановлены
коэффициенты конуса: `angle = angle_120 * scale`, `cos(angle)`, вторая сумма
углов с глобальным смещением, `A = coefficient / (cos2 - cos(angle))`,
`B = 1 - A*cos(angle)` и пары `sin/cos`. Инструкции подтвердили проверку
типа `0x18C == 4`, константу флагов `0x11280A44`, `sin/cos` и вызовы
`0x10758380`, `0x10758CD0`, `0x10758CF0`. Для не-spot источников обе группы
констант и shadow-состояние очищаются. Построение матриц (`0x107CF1D0` и др.)
в conversion не входит и вынесено в сервисный вызов; численные значения
глобалов передаются параметрами.

Проверка [инструкций getter-ов](../research/renderer/evidence/spot_shader_getters_asm.txt)
уточняет второй угол: `0x10758400` читает `+0x120`, а `0x10758E50`
использует `+0x120` и `+0x124`, вычисляя для конечных значений
`max(0, min(field_124, (global_111B9080 - field_120) * scale))`.
Промежуточная граница сохраняется в float32 перед сравнением. Вызовы с
`ECX = EDI` непосредственно видны в ветке типа 4 функции `0x107A7400`;
это отдельная цепочка чтения полей, а не доказанная передача блока
`+0x218..+0x224`, вычисляемого `0x10758D10`. Ограниченная
[модель getter-а](../research/renderer/spot_shader_angles.cpp) не воспроизводит
расширенную точность x87 и незамаскированные исключения. Проверены обычные
ветви ограничения и отдельные unordered-сравнения с NaN; полный
`research/renderer/tests/run_tests.cmd` завершился сообщением
`COMPLETE: all model tests passed`. Это тест модели, а не наблюдение работы
рендера в игре.

[Модель](../research/renderer/shader_spot_tail.cpp) и
[тест](../research/renderer/tests/shader_spot_tail_test.cpp) проверяют формулы
конуса, запись углов, shadow-слово и clearing. Вывод на этом этапе
`research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
light_loader_test: PASS
light_blend_controller_test: PASS
inventory_texture_test: PASS
userdata_assignment_test: PASS
pddi_light_upload_test: PASS
shader_light_constants_test: PASS
shader_spot_tail_test: PASS
```

## Шейдерные константы источника `0x107A7400` (первая часть)

Выгружены [псевдокод](../research/renderer/evidence/shader_constant_upload.txt)
и [инструкции](../research/renderer/evidence/shader_constant_upload_asm.txt)
шейдерного пути. Conversion ограничен первой когерентной частью: геттер
`0x10758760` (`+0x128`) делит цвет между двумя константами, затем пишутся
положение, направление, обратные значения затухания от `0x10758520` и
однокодовые флаги типа по `+0x18C`. Инструкции подтвердили геттер, пару
индексов `0x11280FEC/0x11281094`, бит `0x10` в `+0x14C` и запись
`{0,0,0,1}` при неположительном коэффициенте. Хвост функции со spot-конусом
в модель не входит и представлен сервисным вызовом; индексы остальных
констант также передаются параметрами.

[Модель](../research/renderer/shader_light_constants.cpp) и
[тест](../research/renderer/tests/shader_light_constants_test.cpp) проверяют
разделение цвета, нулевую ветку, положение/направление, обратные значения и
флаги типов. Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
light_loader_test: PASS
light_blend_controller_test: PASS
inventory_texture_test: PASS
userdata_assignment_test: PASS
pddi_light_upload_test: PASS
shader_light_constants_test: PASS
```

## Загрузка констант pddi `0x1076B040`

Выгружены [псевдокод](../research/renderer/evidence/pddi_light_upload.txt) и
[инструкции](../research/renderer/evidence/pddi_light_upload_asm.txt) функции,
которую вызывает батчевая отправка `0x10766470`. Инструкции подтверждают
четыре массива константных слотов по адресам `0x111376AC`, `0x11137694`,
`0x1113767C` и `0x111376C4` с индексацией по номеру слота, установку бита
`0x10` в слове `+0x14C` перед каждой записью и произведения цвета на альфу и
масштаб. Коэффициенты конуса приходят из уже смоделированного `0x10758D10`.
При `decay.kind != 0` пара значений диапазона берётся из этих коэффициентов,
иначе остаются значения по умолчанию; при выключенном источнике shadow-путь
пропускается.

[Модель](../research/renderer/pddi_light_upload.cpp) воспроизводит четыре
записи и ветвления через injectable-сервисы;
[тест](../research/renderer/tests/pddi_light_upload_test.cpp) проверяет цвет,
направление, положение, диапазон и shadow-ветку. Вывод на этом этапе
`research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
light_loader_test: PASS
light_blend_controller_test: PASS
inventory_texture_test: PASS
userdata_assignment_test: PASS
pddi_light_upload_test: PASS
```

## Назначение user data `0x10758BE0`

Свежие [псевдокод](../research/renderer/evidence/userdata_assignment.txt) и
[инструкции](../research/renderer/evidence/userdata_assignment_asm.txt)
показывают простой контракт управления ссылками: новый объект получает вызов
через vtable `+0` с `ECX = new`, старый — через `+4` с `ECX = old`, после чего
указатель сохраняется. Нулевые объекты пропускают вызов. Рядом расположенные
`0x10758C10`/`0x10758C30` делают Release и обнуляют слот. Для Lights слот —
`+0x210`, как установлено геттером `0x107582A0`.

[Модель](../research/renderer/userdata_assignment.cpp) и
[тест](../research/renderer/tests/userdata_assignment_test.cpp) проверяют
порядок AddRef/Release, замену тем же объектом, присваивание нуля и очистку.
Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
light_loader_test: PASS
light_blend_controller_test: PASS
inventory_texture_test: PASS
userdata_assignment_test: PASS
```

## Inventory и загрузка текстур `0x10B9ACD0`

Для оставшейся части загрузчика выгружены
[псевдокод](../research/renderer/evidence/inventory_helpers.txt) и
[инструкции](../research/renderer/evidence/inventory_helpers_asm.txt)
хелперов `0x1060B260`, `0x1060B8A0`, `0x1060B8E0`, `0x1060BAE0`,
`0x1060BA90` и `0x1072D520`. Инструкции уточнили расхождение с псевдокодом:
`advance` и `read_tag` используют счётчик `+0x280`, а `end_property` —
отдельный счётчик `+0x284`; у `read_tag` есть второй путь возврата, читающий
`+0x84` и вычитающий `0xC`. Кадр inventory занимает `0x10` байт. Байт `+0x12`
выбирает между обычным и упакованным чтением. Загрузка текстуры по тегам
`0x1300E/0x1300C/0x13011` состоит из чтения строки, добавления нуля,
интернирования через `0x1005D5E0` и приведения через слот `+0x14` vtable.

[Модель](../research/renderer/inventory_texture.cpp) описывает эти вызовы;
внутренние подробности потока и vtable остаются за injectable-сервисами.
[Тест](../research/renderer/tests/inventory_texture_test.cpp) проверяет
переключатель чтения, `has_next`, `advance`, оба пути `read_tag`, `end` и
загрузку текстуры. Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
light_loader_test: PASS
light_blend_controller_test: PASS
inventory_texture_test: PASS
```

## Смешивающий контроллер `0x107B3320`

Выгружены [псевдокод](../research/renderer/evidence/light_blend_controller.txt)
и [инструкции](../research/renderer/evidence/light_blend_controller_asm.txt)
второго контроллера анимации. Он проверяет `+0x114`, затем для каждого sample из
`+0x28` накапливает цвет, положение, направление, `+0x194`, углы и признак с
весом `0x10777580` и дополнением `1 - weight`. В конце байты цвета
ограничиваются диапазоном `0..255`, упаковываются и масштабируются на
`DAT_10D98924`; байт включения равен 0 или 1 по сравнению накопленного
значения с `DAT_10D94CC4`. Инструкции исправили псевдокод: финальный вызов
`0x107582B0` получает `AL=0/1`, а не слово из возврата `0x107582D0`.

[Модель](../research/renderer/light_blend_controller.cpp) и
[тест](../research/renderer/tests/light_blend_controller_test.cpp) проверяют
взвешенное накопление, насыщение байтов, упаковку цвета и условие включения.
Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
light_loader_test: PASS
light_blend_controller_test: PASS
```

## Загрузчик свойств света `0x10B9ACD0` (dispatch-цикл)

Свежие [псевдокод](../research/renderer/evidence/light_loader.txt) и
[инструкции](../research/renderer/evidence/light_loader_asm.txt) подтверждают,
что таблица переходов обрабатывает теги `0x13001..0x13012`
(`tag - 0x13001 <= 0x11`), а внутри свойств `0x13003`, `0x13004` и `0x13006`
есть вложенные циклы с тегами `0x1300E/0x1300F`, `0x13013` и `0x1300C/0x1300D`.
Вызовы setters подтверждены инструкциями. Это ПЕРВЫЙ conversion: написана
[модель](../research/renderer/light_loader.cpp) только dispatch-цикла и
предшествующих трёх полей; работа с inventory и текстурами остаётся за
внедряемыми сервисами и не реконструирована.

[Тест](../research/renderer/tests/light_loader_test.cpp) проверяет распаковку
упакованного цвета, все основные теги, вложенные циклы, default-ветку и
порядок чтения значений. Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
light_loader_test: PASS
```

## Анимация свойств света `0x107B2FD0`

Свежие [псевдокод](../research/renderer/evidence/light_animation.txt) и
[инструкции](../research/renderer/evidence/light_animation_asm.txt) показывают,
что контроллер проверяет свет по `+0x114` и для каждой из шести пар меток
независимо обновляет свойство: packed-цвет (байты `>>16`, `>>8`, `&0xFF`,
`>>24`, масштаб `DAT_10D98924`), положение, направление, три слова `+0x194`,
два угла (`0x107583C0`, `0x10758410`) и байт включения (`0x107582B0`).
Большой скачок между текущим и следующим положением откатывает время к
`floor(time)`. Инструкции подтвердили смещения, пары меток и аргументы
setters; имена самих меток остаются внешней гипотезой, поэтому в модели
использованы их raw-значения.

[Модель](../research/renderer/light_animation.cpp) и
[тест](../research/renderer/tests/light_animation_test.cpp) проверяют
избирательность dispatch, распаковку цвета, откат времени при телепорте и
отсутствие обновлений при нулевом свете. Вывод на этом этапе
`research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
light_animation_test: PASS
```

## Батчевая отправка источников pddi `0x10766470`

Свежие [псевдокод](../research/renderer/evidence/pddi_light_batch.txt) и
[инструкции](../research/renderer/evidence/pddi_light_batch_asm.txt) показывают,
что функция собирает кандидатов через `0x10756630`, отбирает не более 64
прожекторов (инструкция `CMP ECX,0x100`), отсекает источники, для которых
`(radius + eye_radius)^2 < distance^2` или тип `+0x18C` не равен 4, и
отправляет их группами не более трёх: перед каждой группой очищаются три
константных слота, затем вызывается `0x1076B040` с индексом слота, начинающимся
заново с нуля, и выбирается один из двух vtable-путей отрисовки. Инструкции
опровергли внешнюю гипотезу, что этот диапазон является экземпляром
`std::sort`: вызова сортировки внутри функции нет. Смещения контекста
`+0x90/+0x94/+0x98/+0xA0/+0xCC` подтверждены инструкциями, но их имена остаются
гипотезой.

[Модель](../research/renderer/pddi_light_batch.cpp) воспроизводит отбор,
ёмкость 64, группы по три и оба пути отрисовки через injectable-сервисы;
[тест](../research/renderer/tests/pddi_light_batch_test.cpp) проверяет сброс
флагов, фильтр по радиусу и типу, нумерацию слотов, частичную группу и
переключение пути. Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
pddi_light_batch_test: PASS
```

## Покадровый драйвер света `0x1076E5C0`

Свежие [псевдокод](../research/renderer/evidence/light_frame_driver.txt) и
[инструкции](../research/renderer/evidence/light_frame_driver_asm.txt)
показывают порядок шагов: `0x10717920` возвращает глобальный `LightSelection`,
затем вызывается уже смоделированный `Fill` (`0x10718B30`), после чего
`0x107545E0` проверяет флаг с явно переданным нулевым аргументом; при
установленном флаге вызывается `0x1076E5A0`, и в конце `0x10754690` обходит
связный список контекста. Инструкции подтверждают смещения: `+0x08` с
fallback `+0x04` и аргумент `+0x0C` в `0x1076E5A0`, а также голову списка
`+0x18` и следующий указатель `+0x1C` в `0x10754690`. Поскольку аргумент
`0x107545E0` равен нулю, проверка сводится к биту 0 слова `+0x20`.

[Модель](../research/renderer/light_frame_driver.cpp) описывает порядок и
ветвление через injectable-сервисы; [тест](../research/renderer/tests/light_frame_driver_test.cpp)
проверяет порядок вызовов, включение и пропуск подготовки, выбор `+8`/`+4`
и обход списка. Вывод на этом этапе `research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
light_frame_driver_test: PASS
```

## Worker видимости `0x107283A0`

Из нашего Ghidra-проекта выгружены
[псевдокод](../research/renderer/evidence/visibility_frustum.txt) и
[инструкции](../research/renderer/evidence/visibility_frustum_asm.txt) функции
`pure3d::visibility::Test::RunTest`. Инструкции подтверждают смещения:
входная и выходная битовые маски `+0x8/+0xC`, массив box со stride `0x18`
по `+0x10` (шаг `0x300` на 32 box), плоскости по `+0x18` со stride `0x10`
(`LEA +0x1C` и чтение `[-1]`), число плоскостей `+0xA8`, минимальный размер
`+0xAC`, а также последовательность расчёта слова маски
`(((count+7)>>3)+3)>>2`. По этому материалу написана
[модель](../research/renderer/visibility_frustum.cpp) отбора: для каждого
установленного бита проверяются корректность box, контроль минимального
размера и все плоскости; принятые объекты попадают в выходную маску.

Перекрёстная проверка субагентом `explore` нашла совпадающую реконструкцию в
`prototype_decomp/src/code/pure3d/visibility/src/server.cpp` (функция помечена
как `0x107283A0` и сравнена по регистрам) и структуру `Test` в
`prototype_decomp/src/code/pure3d/visibility.h`. Разметка плагина
`Prototype1-rtx/crates/prototype_rtx/src/engine/visibility.rs` использует те же
смещения, а сигнатура в `engine/hook_patterns.rs` содержит ту же
последовательность расчёта числа слов. Отсюда же приняты исправления имён:
`+0xAC` — `minimumSize`, а не «масштаб дальности»; имена остаются внешней
гипотезой. Их статические значения прочитаны из нашей DLL и зафиксированы в
[light-getters-asm.txt](../research/renderer/evidence/light-getters-asm.txt):
`DAT_10DEA5C8 = 12.0` и `DAT_10D94664 = -0.0` (представление `0x80000000`,
эквивалентное нулю в сравнении). Тесты передают эти значения явно.

[Тест](../research/renderer/tests/visibility_frustum_test.cpp) проверяет
отбор по размеру и корректности box, отсечение плоскостью, пустую входную
маску, второй 32-битный шаг и вырожденный box. Вывод на этом этапе
`research/renderer/tests/run_tests.cmd`:

```text
light_collection_test: PASS
light_fields_test: PASS
light_selection_test: PASS
light_sort_equivalence_test: PASS
vertex_lights_test: PASS
camera_view_test: PASS
visibility_frustum_test: PASS
collect_lights_test: PASS
spot_cone_test: PASS
```

## Внешнее сравнение с плагином на момент исследования

Ссылки этого раздела требуют соседнего репозитория. Описанные фильтры относятся к плагину и не входят в модели OpenPrototype.

1. После вызова оригинальной функции плагин копирует указатели преимущественно
   из первого массива `+0x04/+0x08`; к двум остальным обращается только если
   первый не дал ни одного пригодного указателя. Снимок ограничен 512
   указателями и принимает только записи типов 3 и 4 с установленным байтом
   `+0x158`. Источник: [lights.rs](../../Prototype1-rtx/crates/prototype_rtx/src/engine/lights.rs).
2. Он интерпретирует ряд смещений как положение, цвет, интенсивность и другие
   параметры. Часть этой раскладки ещё требует независимой проверки по
   конструкторам и потребителям движка. Признак `is_dynamic` вычисляется
   из типа Spot, а не считывается как подтверждённый признак движения.
3. Дополнительный экспериментальный фильтр может исключить предполагаемый
   fill. Затем политика конвертации проверяет данные, расстояния и бюджет,
   вычисляет радиус и яркость по собственным формулам и при включённой опции
   может преобразовать один Spot в пару. Источник:
   [api_lights_policy.rs](../../Prototype1-rtx/crates/prototype_rtx/src/policy/api_lights_policy.rs).
4. Оставшиеся записи синхронизируются с кэшем handles и передаются API.
   Число входных записей, кандидатов, handles и реально видимых источников
   не обязано совпадать. Источник:
   [api_lights.rs](../../Prototype1-rtx/crates/prototype_rtx/src/bridge/api_lights.rs).

Отладочные крестики проецируют позиции снимка до этих преобразований; они
рисуются поверх геометрии без проверки глубины. Поэтому их нельзя считать
набором реально созданных или видимых Remix lights. Видимые пользователем
сферы также не атрибутированы конкретным API-вызовам одним скриншотом.

В `0x10754D50` движок выбирает объект по `context+0x08`, а при нуле —
по `context+0x04`. Плагин выбирает указатель так же, но дополнительно
восстанавливает матрицы из полей этого объекта. Просмотренный псевдокод
этой функции сам по себе не доказывает правильность всей матрицы. Проектор
плагина предполагает viewport с началом в `(0, 0)` и размерами основного
render target. Возможное несовпадение viewport, матрицы или времени снимков
камеры и света требует отдельной проверки; по одному скриншоту нельзя выбрать
между этими причинами.

## Необходимые проверки для новой архитектуры

- Проследить конструкторы, заполнение и потребителей каждого используемого
  поля, в том числе реальную систему координат и преобразования.
- Установить происхождение и назначение трёх массивов, условия отбора и
  порядок сортировки, отдельно сохраняя идентичность объекта и его жизненный цикл.
- Разделить исходные наблюдения, решения движка, эвристики плагина и результат
  API; предусмотреть связь одного исходного объекта с нулём, одним или
  несколькими результатами без объявления неподтверждённой видимости.
- Проверить положение камерой и сравнением в кадре; статическая
  реконструкция сама по себе не подтверждает экранную проекцию.

## Модель копирования полей света `0x1075A7A0`

Модель [light_decay_copy.cpp](../research/renderer/light_decay_copy.cpp) воспроизводит операции из [псевдокода](../research/renderer/evidence/light-field-methods.txt): копирование четырёх слов, очистку поля назначения и вызов `0x10715B70`. Название полей остаётся гипотезой, перекрытие источника и назначения не моделируется.

Тест проверяет скопированные слова, очистку поля перед вызовом, аргументы и возвращаемый адрес. Отдельные [инструкции helper](../research/renderer/evidence/func_10715b70_asm.txt) показывают порядок виртуальных вызовов, но тип объекта и их семантика требуют дополнительного подтверждения.

## Состояние spot-shadow `0x107A8E20`

Ограниченная [модель](../research/renderer/shadow_state.cpp) повторяет ветвления `FUN_107A8E20` по DLL evidence в [shader_constant_upload.txt](../research/renderer/evidence/shader_constant_upload.txt): `force == 1` передаёт флаг напрямую; обычный путь требует ненулевой light, младший байт флага `1` и точный результат `1` от `0x10758560`, пропускает повтор уже закэшированной пары через `0x107A6B90`, иначе вызывает opaque `0x107A8A10`. Неуспех очищает кэш `this+0x10/+0x14`, успех записывает указатель и младший байт значения. Внешний проект подсказывает имя `LightingInputs::SetSpotLight`, но доказательством служит DLL evidence; внутренности helper’ов и runtime-поведение не установлены. Тест: `research/renderer/tests/shadow_state_test.cpp`.
