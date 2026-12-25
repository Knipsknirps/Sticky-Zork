idf_component_register(
    SRCS "adventure_ui.cpp" "story_catalog.cpp"
    INCLUDE_DIRS "include"
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
