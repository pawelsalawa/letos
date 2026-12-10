find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(tst_dbtreemodeltest tst_dbtreemodeltest.cpp)
letos_set_test_properties(tst_dbtreemodeltest)
target_link_libraries(tst_dbtreemodeltest Qt::Widgets guiLetos)
