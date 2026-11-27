# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "")
  file(REMOVE_RECURSE
  "src/CMakeFiles/unotesplugin_autogen.dir/AutogenUsed.txt"
  "src/CMakeFiles/unotesplugin_autogen.dir/ParseCache.txt"
  "src/CMakeFiles/unotespluginplugin_autogen.dir/AutogenUsed.txt"
  "src/CMakeFiles/unotespluginplugin_autogen.dir/ParseCache.txt"
  "src/unotesplugin_autogen"
  "src/unotespluginplugin_autogen"
  "tests/CMakeFiles/tst_authparser_autogen.dir/AutogenUsed.txt"
  "tests/CMakeFiles/tst_authparser_autogen.dir/ParseCache.txt"
  "tests/CMakeFiles/tst_localdatabase_autogen.dir/AutogenUsed.txt"
  "tests/CMakeFiles/tst_localdatabase_autogen.dir/ParseCache.txt"
  "tests/CMakeFiles/tst_syncengine_autogen.dir/AutogenUsed.txt"
  "tests/CMakeFiles/tst_syncengine_autogen.dir/ParseCache.txt"
  "tests/tst_authparser_autogen"
  "tests/tst_localdatabase_autogen"
  "tests/tst_syncengine_autogen"
  )
endif()
