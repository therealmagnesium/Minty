---@diagnostic disable: undefined-global
include("Dependencies.lua")
include("Shaders.lua")

workspace("Minty")
configurations({ "Debug", "Release" })
architecture("x86_64")
location("build")

filter("configurations:Debug")
defines({ "MINTY_DEBUG" })
symbols("On")
filter("configurations:Release")
defines({ "MINTY_RELEASE" })
optimize("On")
filter({})

-- Linux paths are case sensitive, so accept either spelling of the folder.
local stb_dir = "vendor/stb_image"
include(stb_dir)

project("minty")
kind("StaticLib")
language("C")
cdialect("C23")
warnings("Extra")
targetdir("bin/%{cfg.buildcfg}/Minty")
files({ "Minty/source/**.h", "Minty/source/**.c" })
includedirs({ "Minty/source" })
externalincludedirs({ stb_dir }) -- "external" keeps the header's warnings quiet
links({ "stb_image" })
Dependencies.use("SDL3")
Shaders.add_build_rules()

project("Sandbox")
kind("ConsoleApp")
language("C")
cdialect("C23")
warnings("Extra")
targetdir("bin/%{cfg.buildcfg}/Sandbox")
files({ "Sandbox/source/**.h", "Sandbox/source/**.c" })
includedirs({ "Minty/source" })
links({ "minty", "stb_image" }) -- static libs do not carry their dependencies along

filter("system:linux")
links({ "m" })
filter({})

postbuildmessage("Minty and Sandbox build complete, copying shaders and assets...")
postbuildcommands(Shaders.copy_commands("%{cfg.targetdir}/Shaders"))

Dependencies.use("SDL3")
