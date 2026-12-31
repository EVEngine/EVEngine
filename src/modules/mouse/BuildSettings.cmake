if(TARGET EVMouse AND TARGET EVImage)
    target_compile_definitions(EVMouse PRIVATE EVE_MOUSE_IMAGE_CURSOR=1)
    target_link_libraries(EVMouse PRIVATE EVImage)
endif()
