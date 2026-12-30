# Generate an assembly stub defining every dynamic symbol the plugin
# leaves undefined and nothing in its (or the harness's) dependency
# tree provides. Run in script mode by tests/CMakeLists.txt with
# PLUGIN, HARNESS, CC, NM, STUB_ASM and STUB_SO defined.
#
# The stub defines each symbol as a trivially returning function.
# Data would not do: the plugin's load-time initializers DO call a
# few of these (the headers' inline Log::logger variable runs the
# CLogger constructor at dlopen), so a called symbol must return
# harmlessly instead of executing data. Symbols that are really data
# (the config value vtables) are only consumed by address on the
# harness path -- pluginAPIVersion is the only plugin code that runs
# (see harness.cpp) -- so a code byte at their address is never read
# as data either.

function(nm_symbols out file style)
    execute_process(COMMAND ${NM} -D ${style} ${file}
        OUTPUT_VARIABLE text RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "nm failed on ${file}")
    endif()
    string(REPLACE "\n" ";" lines "${text}")
    set(syms "")
    foreach(line IN LISTS lines)
        # nm -D lines: "<addr> <type> <name>" for defined symbols,
        # whitespace + "U <name>" for undefined ones.
        if(line MATCHES "^[ \t]*[0-9a-fA-F]*[ \t]+[A-Za-z][ \t]+([^ \t]+)$")
            # Drop any "@@GLIBC_..." version suffix: the stub defines
            # the plain symbol, which is what an unversioned reference
            # binds to.
            string(REGEX REPLACE "@.*$" "" sym "${CMAKE_MATCH_1}")
            list(APPEND syms "${sym}")
        endif()
    endforeach()
    set(${out} "${syms}" PARENT_SCOPE)
endfunction()

# Strong undefined symbols of the plugin. Weak undefineds (nm type
# "w": __gmon_start__, the _ITM_*TMCloneTable pair, ...) are excluded
# on purpose: the runtime resolves them to 0 when absent and callers
# test for exactly that, so defining them -- as data, no less --
# breaks process startup.
execute_process(COMMAND ${NM} -D --undefined-only ${PLUGIN}
    OUTPUT_VARIABLE undef_text RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "nm failed on ${PLUGIN}")
endif()
string(REPLACE "\n" ";" undef_lines "${undef_text}")
set(undef "")
foreach(line IN LISTS undef_lines)
    if(line MATCHES "^[ \t]+U[ \t]+([^ \t]+)$")
        string(REGEX REPLACE "@.*$" "" sym "${CMAKE_MATCH_1}")
        list(APPEND undef "${sym}")
    endif()
endforeach()

# Symbols provided by every library in the plugin's and the harness's
# dependency trees (via ldd), so nothing already resolvable is stubbed.
set(provided "")
foreach(binary ${PLUGIN} ${HARNESS})
    execute_process(COMMAND ldd ${binary}
        OUTPUT_VARIABLE ldd_out RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "ldd failed on ${binary}")
    endif()
    string(REPLACE "\n" ";" lines "${ldd_out}")
    foreach(line IN LISTS lines)
        # ldd lines: "libfoo.so => /path/libfoo.so (0x...)" for most
        # libraries, "/path/ld-linux... (0x...)" for the loader itself,
        # and a path-less "linux-vdso.so.1 (0x...)" line to skip.
        set(lib "")
        if(line MATCHES "=> (/[^ \t]+)")
            set(lib "${CMAKE_MATCH_1}")
        elseif(line MATCHES "^[ \t](/[^ \t]+)")
            set(lib "${CMAKE_MATCH_1}")
        endif()
        if(lib)
            nm_symbols(lib_syms "${lib}" "--defined-only")
            list(APPEND provided ${lib_syms})
        endif()
    endforeach()
endforeach()

set(stub_syms ${undef})
if(provided)
    list(REMOVE_ITEM stub_syms ${provided})
endif()
list(REMOVE_DUPLICATES stub_syms)
list(SORT stub_syms)

set(asm "\t.text\n")
foreach(sym IN LISTS stub_syms)
    string(APPEND asm "\t.globl ${sym}\n\t.type ${sym}, \@function\n${sym}:\n\tret\n")
endforeach()
file(WRITE ${STUB_ASM} "${asm}")

execute_process(COMMAND ${CC} -shared -fPIC -o ${STUB_SO} ${STUB_ASM}
    RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "compiling the stub failed")
endif()
list(LENGTH stub_syms count)
message(STATUS "hypr-access: stub provides ${count} compositor symbols")
