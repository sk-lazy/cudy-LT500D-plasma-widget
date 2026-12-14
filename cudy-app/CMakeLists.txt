cmake_minimum_required(VERSION 3.21)
project(CudySignal VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Network)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(cudy-signal
    src/main.cpp
    src/routerbackend.cpp
    src/routerbackend.h
)

qt_add_qml_module(cudy-signal
    URI CudySignal
    VERSION 1.0
    QML_FILES qml/Main.qml
)

qt_add_resources(cudy-signal app_icon_resource
    PREFIX "/"
    FILES Cudy_Signal_Icon.png
)

target_link_libraries(cudy-signal PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Network
)

install(TARGETS cudy-signal RUNTIME DESTINATION bin)
install(FILES packaging/org.example.cudysignal.desktop DESTINATION share/applications)
install(FILES Cudy_Signal_Icon.png
    DESTINATION share/icons/hicolor/1024x1024/apps
    RENAME org.example.cudysignal.png
)
