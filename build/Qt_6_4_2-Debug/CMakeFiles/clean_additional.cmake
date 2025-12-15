# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Debug")
  file(REMOVE_RECURSE
  "CMakeFiles/appfn_service_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/appfn_service_autogen.dir/ParseCache.txt"
  "appfn_service_autogen"
  )
endif()
