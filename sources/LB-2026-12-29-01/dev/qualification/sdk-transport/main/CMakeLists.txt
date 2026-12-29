idf_component_register(SRCS "sdk_transport_qualification.cpp"
                       PRIV_REQUIRES esp-tls esp_http_server esp_https_server mbedtls
                       REQUIRED_IDF_TARGETS esp32)
set_target_properties(${COMPONENT_LIB} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(${COMPONENT_LIB} PRIVATE -std=c++20 -fno-exceptions -fno-rtti)
target_compile_definitions(${COMPONENT_LIB} PRIVATE LUMA_SDK_TRANSPORT_LINK_QUALIFICATION_ONLY=1)
