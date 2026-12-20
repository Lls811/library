cmake_minimum_required(VERSION 3.16)

project(BooksManagementSystem VERSION 0.1 LANGUAGES CXX)

include(CTest)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Sql LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Sql LinguistTools)

set(TS_FILES)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/BooksManagementSystem_zh_CN.ts")
    list(APPEND TS_FILES BooksManagementSystem_zh_CN.ts)
endif()

set(PROJECT_SOURCES
        src/main.cpp
        src/mainwindow.cpp
        src/mainwindow_auth.cpp
        src/mainwindow_books.cpp
        src/mainwindow_circulation.cpp
        src/mainwindow_ui.h
        src/mainwindow.h
        include/common/domain.h
        include/common/library_api.h
        include/common/applicationcontext.h
        include/common/dashboardpage.h
        include/common/loginpage.h
        include/database/librarydatabase.h
        include/database/databaserevisionwatcher.h
        include/team1_books/bookservice.h
        include/team1_books/bookpage.h
        include/team1_books/kindpage.h
        include/team1_books/bookspage.h
        include/team1_books/bookdetailpage.h
        include/team2_circulation/borrowservice.h
        include/team2_circulation/borrowpage.h
        include/team3_users/workerservice.h
        include/team3_users/userservice.h
        include/team3_users/readermanagementpage.h
        include/team3_users/workermanagementpage.h
        include/team3_users/accountsecurity.h
        include/team4_statistics/statisticsservice.h
        include/team4_statistics/informationservice.h
        include/team4_statistics/statisticspage.h
        include/team4_statistics/settingspage.h
        include/team4_statistics/noticespage.h
        include/team4_statistics/auditpage.h
        src/team4_statistics/statisticsservice.cpp
        src/team4_statistics/informationservice.cpp
        src/team4_statistics/statisticspage.cpp
        src/team4_statistics/settingspage.cpp
        src/team4_statistics/noticespage.cpp
        src/team4_statistics/auditpage.cpp
        src/librarydatabase.cpp
        src/databaserevisionwatcher.cpp
        src/dashboardpage.cpp
        src/loginpage.cpp
        src/team1_books/bookservice.cpp
        src/team1_books/kindservice.cpp
        src/team1_books/bookpage.cpp
        src/team1_books/kindpage.cpp
        src/team1_books/bookspage.cpp
        src/team1_books/bookdetailpage.cpp
                 src/librarydatabase.cpp
        src/team2_circulation/borrowservice.cpp
        src/team2_circulation/borrowpage.cpp
        src/team3_users/workerservice.cpp
        src/team3_users/userservice.cpp
        src/team3_users/readermanagementpage.cpp
        src/team3_users/workermanagementpage.cpp
        src/team3_users/accountsecurity.cpp
        mainwindow.ui
        ${TS_FILES}
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(BooksManagementSystem
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET BooksManagementSystem APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation

    if(TS_FILES)
        qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
    endif()
else()
    if(ANDROID)
        add_library(BooksManagementSystem SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(BooksManagementSystem
            ${PROJECT_SOURCES}
        )
    endif()

    if(TS_FILES)
        qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
    endif()
endif()

target_link_libraries(BooksManagementSystem PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Sql)
target_include_directories(BooksManagementSystem PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.booksmanagementsystem)
endif()
set_target_properties(BooksManagementSystem PROPERTIES
    OUTPUT_NAME "Books Management System"
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS BooksManagementSystem
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(BooksManagementSystem)
endif()

if(BUILD_TESTING)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    option(LIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS
        "Enable tests that connect to the configured MySQL database" OFF)
    add_executable(team3_users_test
        tests/team3_users/user_service_test.cpp
        src/team3_users/accountsecurity.cpp
        src/team3_users/userservice.cpp
        src/team3_users/workerservice.cpp
        src/librarydatabase.cpp
    )
    target_include_directories(team3_users_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team3_users_test PRIVATE
        Qt${QT_VERSION_MAJOR}::Test
        Qt${QT_VERSION_MAJOR}::Sql
    )
    add_test(NAME team3_users_test COMMAND team3_users_test)

    add_executable(page_widgets_test
        include/common/dashboardpage.h
        include/team3_users/readermanagementpage.h
        include/team3_users/workermanagementpage.h
        tests/pages/page_widgets_test.cpp
        src/dashboardpage.cpp
        src/team3_users/readermanagementpage.cpp
        src/team3_users/workermanagementpage.cpp
        src/team3_users/userservice.cpp
        src/team3_users/workerservice.cpp
        src/team3_users/accountsecurity.cpp
        src/librarydatabase.cpp
    )
    target_include_directories(page_widgets_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(page_widgets_test PRIVATE
        Qt${QT_VERSION_MAJOR}::Test
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Sql
    )
    add_test(NAME page_widgets_test COMMAND page_widgets_test)
    set_tests_properties(page_widgets_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(team4_statistics_test
        tests/team4_statistics/statistics_test.cpp
        src/team4_statistics/statisticsservice.cpp
    )
    target_include_directories(team4_statistics_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team4_statistics_test PRIVATE Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME team4_statistics_test COMMAND team4_statistics_test)

    add_executable(team1_books_test
        include/team1_books/bookservice.h
        include/team1_books/bookpage.h
        include/team1_books/kindpage.h
        include/team1_books/bookspage.h
        include/team1_books/bookdetailpage.h
        tests/team1_books/book_pages_test.cpp
        src/team1_books/bookservice.cpp
        src/team1_books/kindservice.cpp
        src/librarydatabase.cpp
        src/team1_books/bookpage.cpp
        src/team1_books/kindpage.cpp
        src/team1_books/bookspage.cpp
        src/team1_books/bookdetailpage.cpp
    )
    target_include_directories(team1_books_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team1_books_test PRIVATE
        Qt${QT_VERSION_MAJOR}::Test
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Sql
    )
    add_test(NAME team1_books_test COMMAND team1_books_test)
    set_tests_properties(team1_books_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(team1_book_service_test
        tests/team1_books/book_service_test.cpp
        src/team1_books/bookservice.cpp
        src/team1_books/kindservice.cpp
        src/librarydatabase.cpp
    )
    target_include_directories(team1_book_service_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team1_book_service_test PRIVATE
        Qt${QT_VERSION_MAJOR}::Test
        Qt${QT_VERSION_MAJOR}::Sql
    )
    add_test(NAME team1_book_service_test COMMAND team1_book_service_test)

    add_executable(team2_circulation_test
        tests/team2_circulation/borrow_service_test.cpp
        src/team2_circulation/borrowservice.cpp
        src/librarydatabase.cpp
    )
    target_include_directories(team2_circulation_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team2_circulation_test PRIVATE
        Qt${QT_VERSION_MAJOR}::Test
        Qt${QT_VERSION_MAJOR}::Sql
    )
    add_test(NAME team2_circulation_test COMMAND team2_circulation_test)
    set_tests_properties(team2_circulation_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(team2_borrow_page_test
        include/team2_circulation/borrowservice.h
        include/team2_circulation/borrowpage.h
        tests/team2_circulation/borrow_page_test.cpp
        src/team2_circulation/borrowservice.cpp
        src/team2_circulation/borrowpage.cpp
        src/librarydatabase.cpp
    )
    target_include_directories(team2_borrow_page_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team2_borrow_page_test PRIVATE
        Qt${QT_VERSION_MAJOR}::Test
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Sql
    )
    add_test(NAME team2_borrow_page_test COMMAND team2_borrow_page_test)
    set_tests_properties(team2_borrow_page_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    if(LIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS)
        add_executable(mysql_connection_test
            tests/database/mysql_connection_test.cpp
            src/librarydatabase.cpp
        )
        target_include_directories(mysql_connection_test PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/include
        )
        target_link_libraries(mysql_connection_test PRIVATE
            Qt${QT_VERSION_MAJOR}::Test
            Qt${QT_VERSION_MAJOR}::Sql
        )
        add_test(NAME mysql_connection_test COMMAND mysql_connection_test)
    endif()
endif()
