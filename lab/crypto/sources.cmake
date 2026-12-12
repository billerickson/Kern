# Include only in the opt-in lab build. No host tests in the firmware.
set(LAB_CRYPTO_INCLUDES "${CMAKE_CURRENT_LIST_DIR}")
set(LAB_CRYPTO_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/lab_crypto.c"
    "${CMAKE_CURRENT_LIST_DIR}/slh_dsa/sha2_256.c"
    "${CMAKE_CURRENT_LIST_DIR}/slh_dsa/slh_dsa.c"
    "${CMAKE_CURRENT_LIST_DIR}/slh_dsa/slh_sha2.c")
