# Другие проекты по Prototype

Пример проверки внешней терминологии по D331 приведён в [разборе типа света](../research/renderer/light_type_origin.ru.md). Числовое отображение подтверждено инструкциями, исходные имена enum остаются гипотезой.

Ссылки проверены 11 декабря 2026 года. Описания основаны на документации
самих проектов; совместимость с нашей сборкой игры отдельно не проверялась.
Чужой код и данные в OpenPrototype не переносились.

- [Arefaris/prototype_decomp](https://github.com/Arefaris/prototype_decomp) —
  реконструкция PC `prototypeenginef.dll` на C++ с сопоставлением функций
  и использованием Visual Studio 2005 SP1. В README приведена статистика
  соответствия и указаны ограничения лицензии; для работы нужна копия игры.
- [pablopenna/prototype-decomp](https://github.com/pablopenna/prototype-decomp) —
  постепенная реконструкция функций PC-версии в C++ с проверкой через замены
  в работающей игре; содержит заметки, аннотации и Ghidra-скрипты.
- [VinTeRuS/proto-re](https://github.com/VinTeRuS/proto-re) и
  [Nazatric/ProtoDroid](https://github.com/Nazatric/ProtoDroid) — Android-порты
  первой Prototype; их устройство и применимость к нашему исследованию ещё не
  анализировались. Это не подтверждение полной реконструкции движка.
- [Prototype1-rtx](https://github.com/bolven08/Prototype1-rtx) — плагин
  совместимости первой игры с RTX Remix, а не декомпиляция всего движка.
