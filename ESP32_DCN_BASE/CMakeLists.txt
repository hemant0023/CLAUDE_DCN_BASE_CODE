# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# CHANGE 2026-12-28: own name instead of app-template.
# REASON: the update page accepts only a program with the same project name.
# The version of this firmware, three numbers. A search for updates offers only a higher one.
set(PROJECT_VER "1.0.6")
project(DCN_BASE)
