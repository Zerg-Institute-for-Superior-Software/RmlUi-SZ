#
# RmlUi-SZ Continuous Structure-Aware Fuzzing Suite
#
# Supports two build modes:
#   1. Standalone deterministic corpus + mutation smoke runner (default):
#        cmake -DRMLUI_FUZZERS=ON ...
#      Works on Linux (GCC/Clang), Windows (MSVC/Clang), and macOS (AppleClang).
#      Registers CTest targets `fuzz/<name>` when BUILD_TESTING=ON.
#   2. Coverage-guided libFuzzer (Clang / OSS-Fuzz / Nightly Fuzz CI):
#        cmake -DRMLUI_FUZZERS=ON -DRMLUI_FUZZERS_LIBFUZZER=ON ...
#

if(CMAKE_CROSSCOMPILING OR ANDROID OR EMSCRIPTEN)
	return()
endif()

add_custom_target(rmlui-fuzzers)

if(RMLUI_FUZZERS_LIBFUZZER)
	target_compile_options(rmlui_core PRIVATE "-fsanitize=fuzzer-no-link")
endif()

set(RMLUI_FUZZ_CORPUS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/corpus")

function(add_rmlui_fuzzer NAME SOURCE)
	set(target "fuzz_${NAME}")
	set(sources "${SOURCE}")
	if(NOT RMLUI_FUZZERS_LIBFUZZER)
		list(APPEND sources "${CMAKE_CURRENT_SOURCE_DIR}/fuzz_main.cpp")
	endif()

	add_executable(${target} ${sources})
	set_common_target_options(${target})
	target_include_directories(${target} PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}"
		"${PROJECT_SOURCE_DIR}/Backends"
	)
	target_link_libraries(${target} PRIVATE RmlUi::Core)

	if(MSVC)
		target_compile_options(${target} PRIVATE /utf-8)
	endif()

	if(RMLUI_FUZZERS_LIBFUZZER)
		target_compile_options(${target} PRIVATE "-fsanitize=fuzzer")
		target_link_options(${target} PRIVATE "-fsanitize=fuzzer")
	endif()

	add_dependencies(rmlui-fuzzers ${target})

	if(BUILD_TESTING)
		set(corpus_dir "${RMLUI_FUZZ_CORPUS_ROOT}/${NAME}")
		if(RMLUI_FUZZERS_LIBFUZZER)
			set(work_corpus_dir "${CMAKE_CURRENT_BINARY_DIR}/work_corpus/${NAME}")
			file(MAKE_DIRECTORY "${work_corpus_dir}")
			add_test(NAME "fuzz/${NAME}"
				COMMAND ${target} -max_total_time=3 -runs=512 "${work_corpus_dir}" "${corpus_dir}"
				WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
		else()
			add_test(NAME "fuzz/${NAME}"
				COMMAND ${target} --mutations 256 "${corpus_dir}"
				WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
		endif()
		set_tests_properties("fuzz/${NAME}" PROPERTIES TIMEOUT 60)
	endif()
endfunction()

add_rmlui_fuzzer(rml_xml fuzz_rml_xml.cpp)
add_rmlui_fuzzer(rcss_stylesheet fuzz_rcss_stylesheet.cpp)
add_rmlui_fuzzer(data_expression fuzz_data_expression.cpp)
add_rmlui_fuzzer(url_utf8 fuzz_url_utf8.cpp)
add_rmlui_fuzzer(tga_loader fuzz_tga_loader.cpp)
