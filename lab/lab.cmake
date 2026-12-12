# Explicitly opt in with -D KERN_SHRINCS_LAB=ON on the simulator or IDF.
include("${CMAKE_CURRENT_LIST_DIR}/crypto/sources.cmake")
set(LAB_SOURCES
    ${LAB_CRYPTO_SOURCES}
    "${CMAKE_CURRENT_LIST_DIR}/tx/lab_tx.c"
    "${CMAKE_CURRENT_LIST_DIR}/lab_io.c"
    "${CMAKE_CURRENT_LIST_DIR}/ui/lab_page.c")
set(LAB_INCLUDES "${CMAKE_CURRENT_LIST_DIR}/.." ${LAB_CRYPTO_INCLUDES})
