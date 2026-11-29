add_executable(llama_serve_tests
  doctest_main.cpp
  test_str.cpp
  test_config.cpp
  test_command_line.cpp
  test_catalog.cpp
  test_recommender.cpp
  test_hardware.cpp
  test_server_process.cpp
  test_health.cpp
  test_supervisor.cpp
  test_tray.cpp
  test_hf.cpp
  test_dialog.cpp
)

target_link_libraries(llama_serve_tests PRIVATE llama_serve_core ws2_32)
target_compile_definitions(llama_serve_tests PRIVATE
  LLAMA_SERVE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME str COMMAND llama_serve_tests "-tc=utf8*")
add_test(NAME config COMMAND llama_serve_tests "-tc=config*")
add_test(NAME command_line COMMAND llama_serve_tests "-tc=*llama serve*" "-tc=local model*" "-tc=build command*")
add_test(NAME catalog COMMAND llama_serve_tests "-tc=catalog*" "-tc=load models*")
add_test(NAME recommender COMMAND llama_serve_tests "-tc=recommend*" "-tc=recommender*")
add_test(NAME hardware COMMAND llama_serve_tests "-tc=detect hardware*" "-tc=describe hardware*")
add_test(NAME server_process COMMAND llama_serve_tests "-tc=server process*")
add_test(NAME health COMMAND llama_serve_tests "-tc=health*")
add_test(NAME supervisor COMMAND llama_serve_tests "-tc=pick local*" "-tc=resolve local*" "-tc=server start*" "-tc=server state*" "-tc=server config*")
add_test(NAME tray COMMAND llama_serve_tests "-tc=tray*" "-tc=hidden window*")
add_test(NAME hf COMMAND llama_serve_tests "-tc=hf*")
add_test(NAME dialogs COMMAND llama_serve_tests "-tc=dialog*")
