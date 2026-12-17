# OpenPrototype

Локальный исследовательский проект по восстановлению устройства рендера
Prototype (2009) и читаемых C++ моделей на основании анализа игровых бинарников.
Это не оригинальные исходники игры и пока не полноценная реализация движка.

- [Исследование света](docs/LIGHT_PIPELINE_RESEARCH.ru.md): наблюдения,
  ограничения и связь с плагином.
- [C++ модели и тесты](research/renderer/): отдельные восстановленные методы
  и сценарии проверки; они не подключаются к игре. Отдельно выделена
  [модель `LightSelection::Fill`](research/renderer/light_selection.cpp) —
  отбор источников и сортировка по расстоянию, и
  [модель загрузки вершинных источников](research/renderer/vertex_lights.cpp) и
  [модель камеры/view](research/renderer/camera_view.cpp) и
  [модель worker'а видимости](research/renderer/visibility_frustum.cpp) и
  [модель CollectLights](research/renderer/collect_lights.cpp) и
  [модель конуса прожектора](research/renderer/spot_cone.cpp) и
  [покадровый драйвер света](research/renderer/light_frame_driver.cpp) и
  [батчевую отправку pddi](research/renderer/pddi_light_batch.cpp) и
  [анимацию свойств света](research/renderer/light_animation.cpp) и
  [dispatch-цикл загрузчика](research/renderer/light_loader.cpp) и
  [смешивающий контроллер](research/renderer/light_blend_controller.cpp) и
  [inventory/загрузку текстур](research/renderer/inventory_texture.cpp) и
  [назначение user data](research/renderer/userdata_assignment.cpp) и
  [загрузку констант pddi](research/renderer/pddi_light_upload.cpp) и
  [шейдерные константы](research/renderer/shader_light_constants.cpp) и
  [spot-ветку шейдерного пути](research/renderer/shader_spot_tail.cpp) и
  [матричные хелперы](research/renderer/shader_matrix_build.cpp).
- [Другие проекты](docs/RELATED_PROJECTS.ru.md): найденные реконструкции и порты.
- [Материалы Ghidra](analysis/ghidra/README.ru.md) и
  [журнал REA](analysis/rea/README.ru.md) находятся локально в `analysis/`.
  Эта папка исключена из Git и должна сохраняться отдельно при переносе проекта.

В исследованных функциях и адресах использована DLL D331 с SHA-256
`d331be205bdde99897952ee88261ab7e63c5c65e36a4660e2a367886a3537071`;
подтверждение других версий и поведение в игре требуют отдельных проверок.
Связанный плагин находится в соседнем каталоге `F:\repos\Prototype1-rtx`.
