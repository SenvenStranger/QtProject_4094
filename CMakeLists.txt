cmake_minimum_required(VERSION 3.20)
project(AutoLabelSystem VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(Python3_EXECUTABLE "F:/tools/Anaconda/Anaconda_envs/envs/yolo15/python.exe")
find_package(Python3 REQUIRED)

# ---- Qt 路径（按实际安装调整）----
# set(CMAKE_PREFIX_PATH "C:/Qt/6.5.0/msvc2019_64")

find_package(Qt6 REQUIRED COMPONENTS
    Core Gui Widgets Network Sql Concurrent
)

# ---- 源文件 ----
set(MODEL_SOURCES
    src/model/DatabaseManager.cpp
    src/model/ImageDataModel.cpp
    src/model/TrainModelData.cpp
    src/model/AnnotationModel.cpp
    src/model/InferenceResult.cpp
)

set(VIEWMODEL_SOURCES
    src/viewmodel/BaseViewModel.cpp
    src/viewmodel/MainViewModel.cpp
    src/viewmodel/AutoLabelViewModel.cpp
    src/viewmodel/EditViewModel.cpp
    src/viewmodel/ManageViewModel.cpp
    src/viewmodel/TrainViewModel.cpp
    src/viewmodel/InferenceViewModel.cpp
    src/viewmodel/QuantizeViewModel.cpp
    src/viewmodel/ManualLabelViewModel.cpp
)

set(VIEW_SOURCES
    src/view/MainWindow.cpp
    src/view/AutoLabelWidget.cpp
    src/view/EditWidget.cpp
    src/view/ManageWidget.cpp
    src/view/TrainWidget.cpp
    src/view/InferenceWidget.cpp
    src/view/ImageCanvas.cpp
    src/view/AnnotationItem.cpp
    src/view/StatusBarWidget.cpp
    src/view/QuantizeWidget.cpp
    src/view/ManualLabelWidget.cpp
    src/view/InferenceHistoryWidget.cpp
    src/view/TrainingChartWidget.cpp
    src/view/TrainResultWidget.cpp
)

set(BRIDGE_SOURCES
    src/bridge/PythonBridge.cpp
    src/bridge/InferenceClient.cpp
)

set(UTILS_SOURCES
    src/utils/Logger.cpp
    src/utils/Settings.cpp
    src/utils/FileUtils.cpp
)

set(ALL_SOURCES
    src/main.cpp
    ${MODEL_SOURCES}
    ${VIEWMODEL_SOURCES}
    ${VIEW_SOURCES}
    ${BRIDGE_SOURCES}
    ${UTILS_SOURCES}
    resources/resources.qrc
)

add_executable(AutoLabelSystem ${ALL_SOURCES})

target_include_directories(AutoLabelSystem PRIVATE
    src/model
    src/viewmodel
    src/view
    src/bridge
    src/utils
)

target_link_libraries(AutoLabelSystem PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
    Qt6::Concurrent
)

# Windows: 不弹出控制台窗口
if(WIN32)
    set_target_properties(AutoLabelSystem PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
