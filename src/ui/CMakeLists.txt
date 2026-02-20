# Сначала создаем список QML файлов
set(QML_FILES
    qml/StackedIconButton.qml
    qml/CustomTabButton.qml
    qml/Main.qml
    qml/SideBar.qml
    qml/DevicePage.qml
    qml/ReportsPage.qml
    qml/ChartsPage.qml
    qml/HelpPage.qml
    qml/LabeledField.qml
    qml/LabeledCheckbox.qml
    qml/CustomComboBox.qml
    qml/RangeSlider.qml

    charts/scripts/temp_chart.js
    charts/page.html
)


set(ICON_FILES
    ../../resources/save.png
    ../../resources/load.png
    ../../resources/stats.png
    ../../resources/journal.png
    ../../resources/menu-burger.png
)

message("Icon files located ${ICON_FILES}")

# Динамическое создание QRC для .qml файлов
set(QRC_CONTENT "<!DOCTYPE RCC><RCC version = \"1.0\"><qresource prefix = \"/\">")
foreach(file ${QML_FILES})
    set(QRC_CONTENT "${QRC_CONTENT}\n    <file>${file}</file>")
endforeach()
set(QRC_CONTENT "${QRC_CONTENT}\n    <file>icons.qrc</file>")
set(QRC_CONTENT "${QRC_CONTENT}\n    <file>shaders/recolor-filter.frag.qsb</file>")
set(QRC_CONTENT "${QRC_CONTENT}\n    <file>charts/page.html</file>")
set(QRC_CONTENT "${QRC_CONTENT}\n    <file>charts/scripts/temp_chart.js</file>")
set(QRC_CONTENT "${QRC_CONTENT}\n    <file>charts/lib/chart.umd.js</file>")
set(QRC_CONTENT "${QRC_CONTENT}\n    <file>charts/lib/qwebchannel.js</file>")
set(QRC_CONTENT "${QRC_CONTENT}\n</qresource>")
set(QRC_CONTENT "${QRC_CONTENT}</RCC>")


# Записываем QRC файл
file(WRITE ${CMAKE_CURRENT_SOURCE_DIR}/ui.qrc ${QRC_CONTENT})


# Динамическое создание QRC для иконок
set(QRC_CONTENT "<!DOCTYPE RCC><RCC version = \"1.0\">")
set(QRC_CONTENT "${QRC_CONTENT}\n<qresource prefix = \"/\">")
foreach(file ${ICON_FILES})
    set(QRC_CONTENT "${QRC_CONTENT}\n    <file alias = \"resources/${file}\">${file}</file>")
endforeach()
set(QRC_CONTENT "${QRC_CONTENT}\n</qresource>")
set(QRC_CONTENT "${QRC_CONTENT}</RCC>")


# Записываем QRC файл
file(WRITE ${CMAKE_CURRENT_SOURCE_DIR}/icons.qrc ${QRC_CONTENT})
# Создаем библиотеку UI
add_library(ui SHARED)

qt6_add_resources(ui "ui_resources"
    ${CMAKE_CURRENT_SOURCE_DIR}/ui.qrc
    ${CMAKE_CURRENT_SOURCE_DIR}/icons.qrc
)


# Устанавливаем свойства библиотеки
target_include_directories(ui
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ui
    PUBLIC
    Qt6::WebEngineQuick
    Qt6::WebChannel
    PRIVATE
    Qt6::Quick
)
