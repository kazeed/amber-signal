set(primary_file "${CMAKE_CURRENT_BINARY_DIR}/vst3-primary.parity")
set(peer_file "${CMAKE_CURRENT_BINARY_DIR}/vst3-peer.parity")
execute_process(COMMAND "${PRIMARY}" --parity "${primary_file}"
    OUTPUT_VARIABLE primary COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${PEER}" --parity "${peer_file}"
    OUTPUT_VARIABLE peer COMMAND_ERROR_IS_FATAL ANY)
# The raw transcript comparison is authoritative; the checksum is a concise log identifier.
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${primary_file}" "${peer_file}"
    COMMAND_ERROR_IS_FATAL ANY)
if(NOT primary STREQUAL peer)
    message(FATAL_ERROR "Diagnostic/non-diagnostic checksum mismatch: ${primary} vs ${peer}")
endif()
file(REMOVE "${primary_file}" "${peer_file}")
message(STATUS "Byte-identical same-build diagnostic parity: ${primary}")
