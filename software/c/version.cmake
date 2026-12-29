# Writes the git commit to version.h. "-dirty" shows that there are changes that are not in a commit.
execute_process(COMMAND git describe --always --dirty OUTPUT_VARIABLE VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT VERSION)
    set(VERSION unknown)
endif()
# This command changes the file only if the version is different.
file(CONFIGURE OUTPUT ${OUTPUT} CONTENT "#define FIRMWARE_VERSION \"${VERSION}\"\n")
