# Services component built on deye_core.
idf_component_register(
    SRCS "services_placeholder.cpp"
        "survey/survey.cpp"
    INCLUDE_DIRS "." "survey"
    REQUIRES deye_core
)
