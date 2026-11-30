add_library(l3 OBJECT)

file(GLOB_RECURSE APP_CXX_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/gpio/*.cpp
)

target_sources(l3 PRIVATE
  ${APP_CXX_SOURCES}
)

target_include_directories(l3 PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(l3 PUBLIC
  stm32cubemx
)
