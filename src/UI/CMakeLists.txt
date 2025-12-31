# Сначала создаем список QML файлов
set(QML_FILES
    CustomTabButton.qml
    Main.qml
    SideBar.qml
    temp_humidity.js
)

# Создаем QRC файл динамически
set(QRC_CONTENT "<!DOCTYPE RCC><RCC version=\"1.0\"><qresource prefix=\"/\">")
foreach(file ${QML_FILES})
    set(QRC_CONTENT "${QRC_CONTENT}\n    <file>${file}</file>")
endforeach()
set(QRC_CONTENT "${QRC_CONTENT}\n</qresource></RCC>")

# Записываем QRC файл
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/ui.qrc ${QRC_CONTENT})

# Создаем библиотеку UI
add_library(UI_lib STATIC)

# Добавляем QRC ресурсы к библиотеке
qt6_add_resources(UI_lib "ui_resources"
    ${CMAKE_CURRENT_BINARY_DIR}/ui.qrc
)

# Устанавливаем свойства библиотеки
target_include_directories(UI_lib
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/UI
)

target_link_libraries(UI_lib
    PRIVATE
    Qt6::Core
    Qt6::Quick
)

# Копируем QML файлы в бинарную директорию для сборки
foreach(qml_file ${QML_FILES})
    configure_file(${qml_file} ${CMAKE_CURRENT_BINARY_DIR}/${qml_file} COPYONLY)
endforeach()
