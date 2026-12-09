cmake_minimum_required(VERSION 3.22)
project(computer_graphics7 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)


find_package(Qt6 COMPONENTS
        Core
        Gui
        Widgets
        REQUIRED)

# Егор: подключение модели многогранника и каркасной отрисовки к приложению.
add_executable(computer_graphics6
        main.cpp
        geometry.cpp geometry.h
        obj_io.cpp obj_io.h
        # Лаба 9 — Егор — вычисление освещения в вершинах.
        lighting.cpp lighting.h
        surface.cpp surface.h
        wireframe_renderer.cpp wireframe_renderer.h
        wireframe_canvas.cpp wireframe_canvas.h
        zbuffer_renderer.cpp zbuffer_renderer.h
        mat4.cpp mat4.h
        projection.cpp projection.h
        mainwindow.cpp mainwindow.h
        camera.h
        camera.cpp
        texture.h
        texture.cpp
        uv_mapping.h
        uv_mapping.cpp)
target_link_libraries(computer_graphics6
        PRIVATE Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

include(CTest)
if(BUILD_TESTING)
    add_executable(lab6_transformations_test
            tests/transformations.cpp geometry.cpp mat4.cpp projection.cpp)
    target_include_directories(lab6_transformations_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    set_target_properties(lab6_transformations_test PROPERTIES
            AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME lab6_transformations COMMAND lab6_transformations_test)

    add_executable(lab6_window_test
            tests/window.cpp mainwindow.cpp mainwindow.h
            wireframe_canvas.cpp wireframe_renderer.cpp
            zbuffer_renderer.cpp camera.cpp lighting.cpp
            geometry.cpp obj_io.cpp surface.cpp mat4.cpp projection.cpp
            texture.cpp uv_mapping.cpp)
    target_include_directories(lab6_window_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(lab6_window_test PRIVATE Qt6::Widgets)
    add_test(NAME lab6_window COMMAND lab6_window_test)
    set_tests_properties(lab6_window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(lab7_obj_test tests/obj.cpp obj_io.cpp geometry.cpp mat4.cpp)
    target_include_directories(lab7_obj_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    set_target_properties(lab7_obj_test PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME lab7_obj COMMAND lab7_obj_test)

    add_executable(lab8_zbuffer_test tests/zbuffer.cpp zbuffer_renderer.cpp
            geometry.cpp mat4.cpp projection.cpp lighting.cpp texture.cpp)
    target_include_directories(lab8_zbuffer_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(lab8_zbuffer_test PRIVATE Qt6::Gui)
    set_target_properties(lab8_zbuffer_test PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME lab8_zbuffer COMMAND lab8_zbuffer_test)

    # Лаба 9 — Егор — проверки нормалей, OBJ и модели Ламберта.
    add_executable(lab9_attributes_lambert_test
            tests/attributes_lambert.cpp geometry.cpp mat4.cpp obj_io.cpp lighting.cpp)
    target_include_directories(lab9_attributes_lambert_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(lab9_attributes_lambert_test PRIVATE Qt6::Gui)
    set_target_properties(lab9_attributes_lambert_test PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME lab9_attributes_lambert COMMAND lab9_attributes_lambert_test)

    # Лаба 9 — Михаил — текстура, развёртка и режим Texture.
    add_executable(lab9_texture_test
            tests/texture.cpp texture.cpp uv_mapping.cpp geometry.cpp mat4.cpp
            obj_io.cpp projection.cpp zbuffer_renderer.cpp lighting.cpp)
    target_include_directories(lab9_texture_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(lab9_texture_test PRIVATE Qt6::Gui)
    set_target_properties(lab9_texture_test PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME lab9_texture COMMAND lab9_texture_test)

    # Windows must be able to find the Qt DLLs when CTest launches the tests.
    if(WIN32)
        set_tests_properties(lab6_window lab8_zbuffer lab9_attributes_lambert lab9_texture PROPERTIES
                ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
endif()
