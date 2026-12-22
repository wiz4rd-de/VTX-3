# Real-time lint (R-E14, AC-E14.2), run as a CTest: project code in core/ locks and logs only through
# vtx3/rt_check.h (rt::Mutex, rt::LockGuard, rt::logMessage), whose test-build counters show any lock or log
# inside render() / midi(). Fails on a direct standard mutex, lock or condition variable, a pthread mutex, or console
# output (printf family, puts, perror, iostreams) anywhere else under core/.
# Usage: cmake -DROOT=<repo> -P tests/check_rt.cmake
if(NOT ROOT)
  message(FATAL_ERROR "ROOT not set")
endif()

set(lock_re "std::(mutex|recursive_mutex|timed_mutex|recursive_timed_mutex|shared_mutex|shared_timed_mutex|lock_guard|unique_lock|scoped_lock|shared_lock|condition_variable)|pthread_mutex|pthread_cond")
set(log_re "(^|[^A-Za-z0-9_])(std::)?(printf|fprintf|vprintf|vfprintf|puts|fputs|perror)[ \t]*\\(|std::(cout|cerr|clog|wcout|wcerr)|<iostream>")

file(GLOB_RECURSE files "${ROOT}/core/*.h" "${ROOT}/core/*.cpp")
set(errors "")
foreach(f ${files})
  get_filename_component(name "${f}" NAME)
  if(name STREQUAL "rt_check.h" OR name STREQUAL "rt_check.cpp")
    continue()
  endif()
  file(STRINGS "${f}" lines)
  set(n 0)
  foreach(line IN LISTS lines)
    math(EXPR n "${n} + 1")
    string(REGEX REPLACE "//.*$" "" code "${line}")
    if(code MATCHES "${lock_re}")
      string(APPEND errors "${f}:${n}: lock outside vtx3/rt_check.h (use rt::Mutex): ${line}\n")
    endif()
    if(code MATCHES "${log_re}")
      string(APPEND errors "${f}:${n}: console output outside vtx3/rt_check.h (use rt::logMessage): ${line}\n")
    endif()
  endforeach()
endforeach()

if(errors)
  message(FATAL_ERROR "Real-time lint failed:\n${errors}")
endif()
message(STATUS "Real-time lint passed (${ROOT}/core)")
