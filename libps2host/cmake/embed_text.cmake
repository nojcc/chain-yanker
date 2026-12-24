# Writes a C++ source file with the contents of text files, in the order they're listed.
#
# usage: cmake -DOUTPUT=... -DNAME=... -DSOURCES=...,... -P embed_text.cmake
#
# NAME is what the array of strings is called, with its namespace.
string(REPLACE "," ";" files "${SOURCES}")
set(result "extern const char* const ${NAME}[];\nconst char* const ${NAME}[] = {\n")
foreach(file IN LISTS files)
    file(READ "${file}" text)
    string(APPEND result "R\"text(${text})text\",\n")
endforeach()
file(WRITE "${OUTPUT}" "${result}nullptr};\n")
