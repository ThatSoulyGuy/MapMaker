cmake_minimum_required(VERSION 3.16)

project(MapMaker VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets LinguistTools)

# Assimp — manual paths (no cmake config in default install)
set(ASSIMP_DIR "C:/Program Files/Assimp" CACHE PATH "Assimp install directory")
set(ASSIMP_INCLUDE_DIR "${ASSIMP_DIR}/include")
if(MSVC)
    set(ASSIMP_LIBRARY "${ASSIMP_DIR}/lib/x64/assimp-vc143-mt.lib")
else()
    # MinGW / Clang: use import library generated from the DLL
    # (generated via: gendef assimp-vc143-mt.dll && dlltool -d assimp-vc143-mt.def -l libassimp.a -D assimp-vc143-mt.dll)
    set(ASSIMP_LIBRARY "${CMAKE_SOURCE_DIR}/libassimp.a")
endif()

set(TS_FILES MapMaker_en_US.ts)

set(CORE_SOURCES
    src/core/Types.hpp
    src/core/GridConstants.hpp
    src/core/Snapping.hpp
    src/core/UvTypes.hpp
)

set(ECS_SOURCES
    src/ecs/Entity.hpp
    src/ecs/Component.hpp
    src/ecs/ComponentStore.hpp
    src/ecs/Registry.hpp
    src/ecs/Components.hpp
)

set(DOCUMENT_SOURCES
    src/document/MaterialStore.hpp
    src/document/MaterialStore.cpp
    src/document/MapDocument.hpp
    src/document/MapDocument.cpp
)

set(EDITOR_SOURCES
    src/editor/EditorActions.hpp
    src/editor/EditorActions.cpp
)

set(RENDERING_SOURCES
    src/rendering/Transform.hpp
    src/rendering/Camera.hpp
    src/rendering/Camera.cpp
    src/rendering/Geometry.hpp
    src/rendering/Geometry.cpp
    src/rendering/Mesh.hpp
    src/rendering/Mesh.cpp
    src/rendering/Renderable.hpp
    src/rendering/MeshRenderable.hpp
    src/rendering/MeshRenderable.cpp
    src/rendering/SceneNode.hpp
    src/rendering/SceneNode.cpp
    src/rendering/Scene.hpp
    src/rendering/Scene.cpp
    src/rendering/Shader.hpp
    src/rendering/Shader.cpp
    src/rendering/SelectionOutline.hpp
    src/rendering/SelectionOutline.cpp
    src/rendering/GridAndAxes.hpp
    src/rendering/GridAndAxes.cpp
    src/rendering/AssimpLoader.hpp
    src/rendering/AssimpLoader.cpp
)

set(BAKING_SOURCES
    src/baking/GreedyBaker.hpp
    src/baking/GreedyBaker.cpp
    src/baking/TextureUtils.hpp
    src/baking/TextureUtils.cpp
)

set(EDITOR_UI_SOURCES
    src/ui/editors/IComponentEditor.hpp
    src/ui/editors/EditorWidgetUtils.hpp
    src/ui/editors/NameEditor.hpp
    src/ui/editors/NameEditor.cpp
    src/ui/editors/GridTransformEditor.hpp
    src/ui/editors/GridTransformEditor.cpp
    src/ui/editors/SlopeEditor.hpp
    src/ui/editors/SlopeEditor.cpp
    src/ui/editors/MaterialEditor.hpp
    src/ui/editors/MaterialEditor.cpp
    src/ui/editors/GameObjectEditor.hpp
    src/ui/editors/GameObjectEditor.cpp
    src/ui/editors/LightEditor.hpp
    src/ui/editors/LightEditor.cpp
)

set(UI_SOURCES
    src/ui/MainWindow.hpp
    src/ui/MainWindow.cpp
    src/ui/mainwindow.ui
    src/ui/Viewport.hpp
    src/ui/Viewport.cpp
    src/ui/PropertyEditorWidget.hpp
    src/ui/PropertyEditorWidget.cpp
    src/ui/ObjectHierarchyWidget.hpp
    src/ui/ObjectHierarchyWidget.cpp
    src/ui/UvEditorDialog.hpp
    src/ui/UvEditorDialog.cpp
)

set(ALL_SOURCES
    src/main.cpp
    ${CORE_SOURCES}
    ${ECS_SOURCES}
    ${DOCUMENT_SOURCES}
    ${EDITOR_SOURCES}
    ${RENDERING_SOURCES}
    ${BAKING_SOURCES}
    ${EDITOR_UI_SOURCES}
    ${UI_SOURCES}
    ${TS_FILES}
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(MapMaker
        MANUAL_FINALIZATION
        ${ALL_SOURCES}
    )

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
else()
    if(ANDROID)
        add_library(MapMaker SHARED
            ${ALL_SOURCES}
        )
    else()
        add_executable(MapMaker
            ${ALL_SOURCES}
        )
    endif()

    qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
endif()

target_include_directories(MapMaker PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(MapMaker PRIVATE ${ASSIMP_INCLUDE_DIR})
target_link_libraries(MapMaker PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::OpenGL Qt${QT_VERSION_MAJOR}::OpenGLWidgets ${ASSIMP_LIBRARY})
target_compile_definitions(MapMaker PRIVATE ASSETS_DIR="${CMAKE_SOURCE_DIR}/Assets")

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.MapMaker)
endif()
set_target_properties(MapMaker PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

# Copy Assimp DLL next to the executable after build
add_custom_command(TARGET MapMaker POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ASSIMP_DIR}/bin/x64/assimp-vc143-mt.dll"
        "$<TARGET_FILE_DIR:MapMaker>"
)

include(GNUInstallDirs)
install(TARGETS MapMaker
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(MapMaker)
endif()
