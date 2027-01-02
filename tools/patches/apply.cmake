# Applies the patches of a library in the source folder, which is the working directory.
# cmake -DPATCH=<program> -P apply.cmake <patch>...
#
# CMake runs this again in an existing build folder once the list changes. Those that are in come off
# first, from the last to the first, since macOS' patch would take them back without an error.
set(files)
foreach(index RANGE 4 ${CMAKE_ARGC})
  if(index LESS CMAKE_ARGC)
    list(APPEND files ${CMAKE_CURRENT_LIST_DIR}/${CMAKE_ARGV${index}})
  endif()
endforeach()

set(applied ${files})
list(REVERSE applied)
foreach(file IN LISTS applied)
  execute_process(
    COMMAND ${PATCH} -p1 -R -f --dry-run -i ${file}
    RESULT_VARIABLE missing
    OUTPUT_QUIET ERROR_QUIET)
  if(NOT missing)
    execute_process(COMMAND ${PATCH} -p1 -R -f -i ${file} COMMAND_ERROR_IS_FATAL ANY)
  endif()
endforeach()

foreach(file IN LISTS files)
  execute_process(COMMAND ${PATCH} -p1 -i ${file} COMMAND_ERROR_IS_FATAL ANY)
endforeach()
