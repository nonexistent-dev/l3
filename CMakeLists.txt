add_library(l3 INTERFACE)

# target_sources(l3 PRIVATE
#   ${APP_CXX_SOURCES}
# )

target_compile_features(l3 INTERFACE cxx_std_17)

target_include_directories(l3 INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(l3 INTERFACE
  stm32cubemx
)
