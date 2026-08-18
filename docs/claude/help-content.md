# Help tab — content

**Содержимое справки ещё не предоставлено.** UI готов к загрузке готового текста без
изменения layout — см. `help-ui.md` для архитектуры оболочки.

## Единственная точка вставки

`src/ui/qml/HelpContent.qml` — и больше ничего. Замените `sections` в этом файле на
готовый контент; `HelpPage.qml`, `HelpNavigation`-часть, `HelpSection.qml`,
`HelpBlock.qml` менять не нужно.

## Формат

```js
sections: [
    {
        title: qsTr("Название раздела"),
        blocks: [
            { type: "heading", content: qsTr("...") },
            { type: "text", content: qsTr("...") },
            { type: "list", items: [qsTr("..."), qsTr("...")] },
            { type: "numberedList", items: [qsTr("..."), qsTr("...")] },
            { type: "note", content: qsTr("...") },
            { type: "warning", content: qsTr("...") },
            { type: "image", source: "qrc:/resources/help/....png", caption: qsTr("...") }
        ]
    },
    ...
]
```

- `title` появляется и в левой навигации, и как заголовок раздела в контенте.
- Порядок `sections` = порядок в навигации.
- `image.source` — путь к ресурсу; изображений пока нет, папки `resources/help/` тоже
  нет. Когда появятся файлы изображений, добавить их туда и зарегистрировать новый
  `qt_add_resources(ui "help_resources" PREFIX "/" FILES ...)` блок в
  `src/ui/CMakeLists.txt` (по аналогии с существующими `sound_resources`/
  `chart_resources` блоками) — `caption` необязателен.

## Что дальше

1. Получить готовый текст справки.
2. Разбить его на разделы + блоки по формату выше (или попросить сразу в этом
   формате).
3. Заменить `sections` в `HelpContent.qml`.
4. Пересобрать проект.
5. Готово — layout, навигация, скролл, стили не меняются.

Если картинки будут — добавить файлы в `resources/help/` + CMake-блок (см. выше) до
шага 3.
