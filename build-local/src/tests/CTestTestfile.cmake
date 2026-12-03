# CMake generated Testfile for 
# Source directory: /srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests
# Build directory: /srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-local/src/tests
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test(wtest "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-local/src/tests/wtest")
set_tests_properties(wtest PROPERTIES  _BACKTRACE_TRIPLES "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;28;add_test;/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;0;")
add_test(rtest "/usr/bin/cmake" "-DOUT=/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-local/src/tests/rtest.out" "-DDATA=/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/rtestok.dat" "-DCMD=/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-local/src/tests/rtest" "-P" "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/compare_test.cmake")
set_tests_properties(rtest PROPERTIES  DEPENDS "wtest" _BACKTRACE_TRIPLES "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;19;add_test;/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;29;add_compare_test;/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;0;")
add_test(ftest "/usr/bin/cmake" "-DOUT=/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-local/src/tests/ftest.out" "-DDATA=/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/ftestok.dat" "-DCMD=/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-local/src/tests/ftest" "-P" "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/compare_test.cmake")
set_tests_properties(ftest PROPERTIES  DEPENDS "wtest" _BACKTRACE_TRIPLES "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;19;add_test;/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;30;add_compare_test;/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;0;")
add_test(halftest "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-local/src/tests/halftest")
set_tests_properties(halftest PROPERTIES  _BACKTRACE_TRIPLES "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;31;add_test;/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;0;")
add_test(reducetest "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-local/src/tests/reducetest")
set_tests_properties(reducetest PROPERTIES  _BACKTRACE_TRIPLES "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;32;add_test;/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/tests/CMakeLists.txt;0;")
