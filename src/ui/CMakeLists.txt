# Сначала создаем список QML файлов
set(QML_FILES
    qml/StackedIconButton.qml
    qml/CustomTabButton.qml
    qml/Main.qml
    qml/SideBar.qml
    scripts/temp_humidity.js
)

set(ICON_FILES
    ${CMAKE_SOURCE_DIR}/resources/save.png
    ${CMAKE_SOURCE_DIR}/resources/load.png
    ${CMAKE_SOURCE_DIR}/resources/stats.png
    ${CMAKE_SOURCE_DIR}/resources/journal.png
    ${CMAKE_SOURCE_DIR}/resources/menu-burger.png
)

message("Icon files located ${ICON_FILES}")

# Динамическое создание QRC для .qml файлов
set(QRC_CONTENT "<!DOCTYPE RCC><RCC version=\"1.0\"><qresource prefix=\"/\">")
foreach(file ${QML_FILES})
    set(QRC_CONTENT "${QRC_CONTENT}\n    <file>${file}</file>")
endforeach()
set(QRC_CONTENT "${QRC_CONTENT}\n</qresource>")
set(QRC_CONTENT "${QRC_CONTENT}</RCC>")


# Записываем QRC файл
file(WRITE ${CMAKE_CURRENT_SOURCE_DIR}/ui.qrc ${QRC_CONTENT})



# Динамическое создание QRC для иконок
set(QRC_CONTENT "<!DOCTYPE RCC><RCC version=\"1.0\">")
set(QRC_CONTENT "${QRC_CONTENT}\n<qresource prefix=\"resources/\">")
foreach(file ${ICON_FILES})
    set(QRC_CONTENT "${QRC_CONTENT}\n    <file>${file}</file>")
endforeach()
set(QRC_CONTENT "${QRC_CONTENT}\n</qresource>")
set(QRC_CONTENT "${QRC_CONTENT}</RCC>")


# Записываем QRC файл
file(WRITE ${CMAKE_CURRENT_SOURCE_DIR}/icons.qrc ${QRC_CONTENT})
# Создаем библиотеку UI
add_library(ui SHARED)

# Добавляем QRC ресурсы к библиотеке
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
    PRIVATE
    # Qt6::Core
    Qt6::Quick
)
