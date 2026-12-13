---@diagnostic disable: undefined-global
-- stb_image as its own static library. Included by the root premake5.lua, inside the workspace.
-- Paths here are relative to this folder.

project("stb_image")
kind("StaticLib")
language("C")
cdialect("C23")
warnings("Off") -- third-party code
targetdir("bin")
files({ "stb_image.h", "stb_image.c" })
