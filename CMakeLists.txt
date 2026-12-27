cmake_minimum_required(VERSION 3.16)
project(BooksManagementSystem VERSION 0.1 LANGUAGES CXX)
include(CTest)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Widgets Sql Network LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Widgets Sql Network LinguistTools)

set(LIBRARY_DOMAIN_SOURCES
    src/application/contracts/LoanView.cpp
    src/domain/AccountSecurity.cpp
)
add_library(library_domain STATIC ${LIBRARY_DOMAIN_SOURCES})
target_include_directories(library_domain PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(library_domain PUBLIC Qt${QT_VERSION_MAJOR}::Core)

set(LIBRARY_APPLICATION_SOURCES
    src/application/BookApplicationService.cpp
    src/application/LoanApplicationService.cpp
    src/application/AuthApplicationService.cpp
    src/application/UserApplicationService.cpp
    src/application/StatisticsApplicationService.cpp
    src/application/SettingsApplicationService.cpp
    src/application/NoticeApplicationService.cpp
    src/application/AuditApplicationService.cpp
    src/application/DashboardApplicationService.cpp
    src/application/NotificationApplicationService.cpp
)
add_library(library_application STATIC ${LIBRARY_APPLICATION_SOURCES})
target_include_directories(library_application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(library_application PUBLIC library_domain Qt${QT_VERSION_MAJOR}::Core)

set(LIBRARY_INFRASTRUCTURE_SOURCES
    src/infrastructure/config/ConnectionSettings.cpp
    src/infrastructure/config/ConnectionSettings.h
    src/infrastructure/mysql/MySqlConnection.cpp
    src/infrastructure/mysql/MigrationManager.cpp
    src/infrastructure/mysql/DataRevisions.cpp
    src/infrastructure/mysql/DatabaseRevisionWatcher.cpp
    src/infrastructure/mysql/DatabaseRevisionWatcher.h
    src/infrastructure/repositories/MySqlRepositoryBase.cpp
    src/infrastructure/repositories/MySqlBookRepository.cpp
    src/infrastructure/repositories/MySqlLoanRepository.cpp
    src/infrastructure/repositories/MySqlUserRepository.cpp
    src/infrastructure/repositories/MySqlSystemRepository.cpp
    src/infrastructure/repositories/MySqlAuthenticationRepository.cpp
    src/infrastructure/ApplicationServices.cpp
)
add_library(library_infrastructure STATIC ${LIBRARY_INFRASTRUCTURE_SOURCES})
target_include_directories(library_infrastructure PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(library_infrastructure PUBLIC library_application Qt${QT_VERSION_MAJOR}::Sql)
# Windows DPAPI 用于加密保存的数据库密码（当前用户上下文）。
if(WIN32)
    target_link_libraries(library_infrastructure PUBLIC crypt32)
endif()

add_library(library_network STATIC
    src/network/Json.cpp
    src/infrastructure/remote/RemoteServiceRegistry.cpp
    src/infrastructure/remote/RemoteServiceRegistry.h)
target_include_directories(library_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(library_network PUBLIC Qt${QT_VERSION_MAJOR}::Network)

add_executable(LibraryServer src/server/main.cpp src/server/Api.cpp)
target_include_directories(LibraryServer PRIVATE third_party/httplib)
target_link_libraries(LibraryServer PRIVATE library_infrastructure library_network)
if(WIN32)
    target_link_libraries(LibraryServer PRIVATE ws2_32)
endif()

# 表现层公共控件：只依赖 Qt Widgets，不感知 ServiceRegistry / 数据库。
set(LIBRARY_PRESENTATION_WIDGET_SOURCES
    src/presentation/style/styleloader.cpp
    src/presentation/style/styleloader.h
    src/presentation/style/styletokens.h
    src/presentation/widgets/statcard.cpp
    src/presentation/widgets/statcard.h
    src/presentation/widgets/searchbar.cpp
    src/presentation/widgets/searchbar.h
    src/presentation/widgets/statusbadge.cpp
    src/presentation/widgets/statusbadge.h
    src/presentation/widgets/confirmdialog.cpp
    src/presentation/widgets/confirmdialog.h
    src/presentation/widgets/chartwidget.cpp
    src/presentation/widgets/chartwidget.h
    src/presentation/widgets/commonwidgets.cpp
    src/presentation/widgets/commonwidgets.h
    src/presentation/widgets/bookcover.cpp
    src/presentation/widgets/bookcover.h
    src/presentation/widgets/tablekit.cpp
    src/presentation/widgets/tablekit.h
)
add_library(library_presentation_widgets STATIC ${LIBRARY_PRESENTATION_WIDGET_SOURCES})
target_include_directories(library_presentation_widgets PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(library_presentation_widgets PUBLIC Qt${QT_VERSION_MAJOR}::Widgets)

# Aggregate target used by the executable and tests; layer boundaries are enforced by the three targets above.
add_library(library_core INTERFACE)
target_link_libraries(library_core INTERFACE
    library_infrastructure
    library_network
    library_application
    library_domain
    library_presentation_widgets
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Sql
)

set(UI_SOURCES
    src/network/ClientStartup.cpp
    src/presentation/mainwindow/mainwindow.cpp
    src/presentation/mainwindow/mainwindow_auth.cpp
    src/presentation/mainwindow/mainwindow_books.cpp
    src/presentation/mainwindow/mainwindow_circulation.cpp
    src/presentation/mainwindow/mainwindow_shell.cpp
    src/presentation/mainwindow/mainwindow.h
    src/presentation/mainwindow/mainwindow.ui
    src/presentation/pages/dashboardpage.cpp
    src/presentation/pages/dashboardpage.h
    src/presentation/pages/loginpage.cpp
    src/presentation/pages/loginpage.h
    src/presentation/pages/bookpage.cpp
    src/presentation/pages/bookpage.h
    src/presentation/pages/kindpage.cpp
    src/presentation/pages/kindpage.h
    src/presentation/pages/bookspage.cpp
    src/presentation/pages/bookspage.h
    src/presentation/pages/bookdetailpage.cpp
    src/presentation/pages/bookdetailpage.h
    src/presentation/pages/borrowpage.cpp
    src/presentation/pages/borrowpage.h
    src/presentation/pages/readermanagementpage.cpp
    src/presentation/pages/readermanagementpage.h
    src/presentation/pages/workermanagementpage.cpp
    src/presentation/pages/workermanagementpage.h
    src/presentation/pages/statisticspage.cpp
    src/presentation/pages/statisticspage.h
    src/presentation/pages/settingspage.cpp
    src/presentation/pages/settingspage.h
    src/presentation/pages/noticespage.cpp
    src/presentation/pages/noticespage.h
    src/presentation/pages/auditpage.cpp
    src/presentation/pages/auditpage.h
    src/presentation/style/style.qrc
)
add_library(library_ui STATIC ${UI_SOURCES})
target_link_libraries(library_ui PUBLIC library_presentation_widgets library_network library_domain)
add_executable(LibraryClient WIN32 src/network/client_main.cpp)
target_link_libraries(LibraryClient PRIVATE library_ui)
set(APP_SOURCES src/main.cpp src/presentation/dialogs/databasesetupdialog.cpp
    src/presentation/dialogs/databasesetupdialog.h)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/BooksManagementSystem_zh_CN.ts")
    set(TS_FILES BooksManagementSystem_zh_CN.ts)
endif()
if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(BooksManagementSystem MANUAL_FINALIZATION ${APP_SOURCES} ${TS_FILES})
    if(TS_FILES)
        qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
    endif()
else()
    add_executable(BooksManagementSystem ${APP_SOURCES} ${TS_FILES})
    if(TS_FILES)
        qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
    endif()
endif()
target_link_libraries(BooksManagementSystem PRIVATE library_ui library_core Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Sql)
set_target_properties(BooksManagementSystem PROPERTIES
    OUTPUT_NAME "Books Management System"
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)
if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(BooksManagementSystem)
endif()

if(BUILD_TESTING)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    option(LIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS "Enable tests that connect to configured MySQL" OFF)

    function(add_library_test name source)
        add_executable(${name} ${source} ${ARGN})
        target_link_libraries(${name} PRIVATE library_core Qt${QT_VERSION_MAJOR}::Test)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    add_executable(network_test tests/network/network_test.cpp)
    target_link_libraries(network_test PRIVATE library_ui Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME network_test COMMAND network_test)
    set_tests_properties(network_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_library_test(application_contracts_test tests/application_contracts_test.cpp)
    add_library_test(presentation_contracts_test tests/application/presentation_contracts_test.cpp)
    add_library_test(connection_settings_test tests/database/connection_settings_test.cpp)
    add_library_test(application_quality_test tests/application/application_quality_test.cpp)
    add_library_test(authapplicationservice_test tests/application/authapplicationservice_test.cpp)
    add_library_test(team1_book_service_test tests/team1_books/book_service_test.cpp)
    add_library_test(team2_circulation_test tests/team2_circulation/borrow_service_test.cpp)
    add_library_test(team3_users_test tests/team3_users/user_service_test.cpp)
    add_library_test(team4_statistics_test tests/team4_statistics/statistics_test.cpp)
    add_library_test(team1_books_test tests/team1_books/book_pages_test.cpp
        src/presentation/pages/bookspage.cpp src/presentation/pages/bookdetailpage.cpp
        src/presentation/pages/bookspage.h src/presentation/pages/bookdetailpage.h)
    add_library_test(team2_borrow_page_test tests/team2_circulation/borrow_page_test.cpp
        src/presentation/pages/borrowpage.cpp src/presentation/pages/borrowpage.h)
    add_library_test(page_widgets_test tests/pages/page_widgets_test.cpp
        src/presentation/pages/dashboardpage.cpp
        src/presentation/pages/kindpage.cpp
        src/presentation/pages/readermanagementpage.cpp
        src/presentation/pages/workermanagementpage.cpp
        src/presentation/pages/dashboardpage.h
        src/presentation/pages/kindpage.h
        src/presentation/pages/readermanagementpage.h
        src/presentation/pages/workermanagementpage.h)
    set_tests_properties(team1_books_test team2_borrow_page_test page_widgets_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    if(LIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS)
        add_library_test(mysql_connection_test tests/database/mysql_connection_test.cpp)
    endif()
endif()
