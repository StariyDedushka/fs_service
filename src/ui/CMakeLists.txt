# Сначала создаем список QML файлов
add_library(ui STATIC)

set_source_files_properties(qml/AppTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE true)

qt_add_qml_module(ui
    URI fs_service.UI
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fs_service/UI
    QML_FILES
        qml/StackedIconButton.qml
        qml/CustomTabButton.qml
        qml/BouncyButton.qml
        qml/Main.qml
        qml/SideBar.qml
        qml/MainPage.qml
        qml/ReportsPage.qml
        qml/ChartsPage.qml
        qml/ChartExportView.qml
        qml/HelpPage.qml
        qml/HelpContent.qml
        qml/HelpSection.qml
        qml/HelpBlock.qml
        qml/HelpNavItem.qml
        qml/SDCardPage.qml
        qml/DevicePage.qml
        qml/LabeledField.qml
        qml/LabeledCheckbox.qml
        qml/AppCheckBox.qml
        qml/CustomComboBox.qml
        qml/CustomRangeSlider.qml
        qml/SnapSlider.qml
        qml/DisplayField.qml
        qml/SevenSegmentDisplay.qml

        qml/TableIntervals.qml
        qml/TableViolations.qml
        qml/DisplayScreen.qml
        qml/LcdLabel.qml
        qml/LcdSign1.qml
        qml/LcdSign2.qml
        qml/DateTimeInput.qml
        qml/DateInput.qml
        qml/AppTheme.qml
        qml/ProgressIndicator.qml
        qml/StatusPopup.qml
        QML_FILES qml/DaemonPage.qml
        QML_FILES qml/DaemonReportSettingsForm.qml
        QML_FILES qml/SetupWizardPage.qml
        QML_FILES qml/WizardStepWelcome.qml
        QML_FILES qml/WizardStepConnect.qml
        QML_FILES qml/WizardStepDownload.qml
        QML_FILES qml/WizardStepConfigureDevice.qml
        QML_FILES qml/WizardStepReportSettings.qml
        QML_FILES qml/WizardStepSummary.qml
)


qt_add_resources(ui "sound_resources"
    PREFIX "/"
    FILES
        ../../resources/sounds/error.wav
        ../../resources/sounds/success.wav
        ../../resources/sounds/click1.wav
        ../../resources/sounds/click2.wav
)

qt_add_resources(ui "chart_resources"
    PREFIX "/"
    FILES
        charts/page.html
        charts/scripts/temp_chart.js
        charts/scripts/chart-datasets.js
        charts/lib/chart.umd.min.js
        charts/lib/qwebchannel.js
        charts/lib/html2canvas.min.js
        charts/lib/jspdf.umd.min.js
)

qt_add_resources(ui "shader_resources"
    PREFIX "/"
    FILES
        shaders/recolor-filter.frag.qsb
)

qt_add_resources(ui "font_resources"
    PREFIX "/"
    FILES
        ../../resources/fonts/Segment7-4Gml.otf
)

set(ICON_FILES
    ../../resources/save.png
    ../../resources/load.png
    ../../resources/stats.png
    ../../resources/journal.png
    ../../resources/menu-burger.png
)

# Application icon (window/taskbar icon, Main.qml's Window.icon) -- resources/icon.png
# is not part of the repo; drop a PNG there with exactly that name to brand a build.
# Optional and guarded: the build succeeds without it (Main.qml just has no custom
# icon set). qt_add_resources needs the file to exist at CMake *configure* time (not
# just build time), so adding resources/icon.png for the first time needs a fresh
# `cmake` reconfigure, not only a rebuild -- replacing an already-picked-up icon.png
# with a new one afterward only needs a rebuild. See docs/claude/app-icon.md.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../resources/icon.png")
    list(APPEND ICON_FILES ../../resources/icon.png)
endif()


qt_add_resources(ui "icon_resources"
    PREFIX "/"
    FILES
        ${ICON_FILES}
)

target_include_directories(ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(ui
    PUBLIC
    uiplugin
        Qt6::WebEngineQuick
        Qt6::WebChannel
        Qt6::Multimedia
    PRIVATE
        Qt6::Quick
)


message("Icon files located ${ICON_FILES}")
