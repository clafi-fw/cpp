if(NOT EXISTS "${OUTPUT_DIR}/Language.cfg")
    file(COPY "${CMAKE_CURRENT_LIST_DIR}/Language.cfg" DESTINATION "${OUTPUT_DIR}")
endif()
