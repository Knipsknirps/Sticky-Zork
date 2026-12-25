idf_component_register(
    SRCS
        "blorb.cpp" "branch.cpp" "dict.cpp" "iff.cpp" "io.cpp" "mathop.cpp"
        "meta.cpp" "memory.cpp" "objects.cpp" "options.cpp" "osdep.cpp"
        "patches.cpp" "process.cpp" "random.cpp" "screen.cpp" "sound.cpp"
        "stack.cpp" "stash.cpp" "unicode.cpp" "util.cpp" "zoom.cpp" "zterp.cpp"
    INCLUDE_DIRS "."
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_definitions(${COMPONENT_LIB} PRIVATE main=bocfel_main ZTERP_NO_CURSES)
