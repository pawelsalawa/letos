find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(tst_taskbartest tst_taskbartest.cpp)
letos_set_test_properties(tst_taskbartest)
target_link_libraries(tst_taskbartest Qt::Widgets guiLetos)
