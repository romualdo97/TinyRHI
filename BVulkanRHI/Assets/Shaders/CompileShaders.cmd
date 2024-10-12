@echo off

:: --HAS ENDING BACKSLASH
set batdir=%~dp0
:: --MISSING ENDING BACKSLASH
:: set batdir=%CD%
pushd "%batdir%"

glslc.exe HelloFragment.frag -o HelloFragment.spv
glslc.exe HelloFragment.frag -S -o HelloFragment.assembly.spv

glslc.exe HelloVertex.vert -o HelloVertex.spv
glslc.exe HelloVertex.vert -S -o HelloVertex.assembly.spv
