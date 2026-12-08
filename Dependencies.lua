---@diagnostic disable: undefined-global
-- Dependencies.lua
--
-- Each dependency lives in a git submodule under Vendor/. At generate time we:
--   1. use the system copy if pkg-config finds one (Linux/macOS), otherwise
--   2. make sure the source exists (submodule init, or a shallow clone as a fallback), and
--   3. build + install it with CMake into Vendor/<name>/install if that has not been done yet.
--
-- Actions:   premake5 deps    force a rebuild of every dependency
--            premake5 clean   remove generated files and binaries (add --deps for dependency builds too)
-- Options:   --no-deps        skip the dependency check during generation

Dependencies = {}

newoption({
    trigger = "no-deps",
    description = "Skip cloning/building dependencies while generating project files",
})

newoption({
    trigger = "deps",
    description = "With 'clean': also remove dependency build and install folders",
})

local rootDir = _MAIN_SCRIPT_DIR

local list = {
    SDL3 = {
        dir = "Vendor/SDL",
        url = "https://github.com/libsdl-org/SDL.git",
        tag = "release-3.4.22", -- used by the clone fallback; submodules use whatever commit is checked out
        pkgConfig = "sdl3",
        library = "SDL3",
        cmakeArgs = {
            "-DSDL_SHARED=ON",
            "-DSDL_STATIC=OFF",
            "-DSDL_TESTS=OFF",
            "-DSDL_EXAMPLES=OFF",
            "-DSDL_INSTALL_TESTS=OFF",
        },
    },
}

--------------------------------------------------------------------------------------------------------------------------

local function absolute(relative)
    return path.join(rootDir, relative)
end

local function run(command)
    print("> " .. command)
    local ok = os.execute(command)
    return ok == true or ok == 0
end

local function abort(message)
    error("Dependencies: " .. message, 0)
end

local function installDir(dep)
    return absolute(dep.dir .. "/install")
end

local function libDir(dep)
    local base = installDir(dep)
    -- Some Linux distros install to lib64 instead of lib.
    if os.isdir(path.join(base, "lib64")) and not os.isdir(path.join(base, "lib")) then
        return path.join(base, "lib64")
    end
    return path.join(base, "lib")
end

local function isInstalled(dep)
    return os.isdir(path.join(installDir(dep), "include"))
end

local function systemVersion(dep)
    if not dep.pkgConfig or os.host() == "windows" then
        return nil
    end
    local output, code = os.outputof("pkg-config --modversion " .. dep.pkgConfig .. " 2>/dev/null")
    if code == 0 and output and output ~= "" then
        return output
    end
    return nil
end

local function hasTool(tool)
    local probe = os.host() == "windows" and ("where " .. tool .. " >nul 2>nul")
        or ("command -v " .. tool .. " >/dev/null 2>&1")
    return os.execute(probe) == true or os.execute(probe) == 0
end

-- os.rmdir can leave symlinks behind (libSDL3.so -> libSDL3.so.0), so use the shell.
local function removeDir(relative)
    local target = absolute(relative)
    if not os.isdir(target) then
        return
    end
    print("Removing " .. relative)
    if os.host() == "windows" then
        os.execute('rmdir /s /q "' .. path.translate(target) .. '"')
    else
        os.execute('rm -rf "' .. target .. '"')
    end
end

--------------------------------------------------------------------------------------------------------------------------

local function ensureSource(dep)
    local source = absolute(dep.dir)
    if os.isfile(path.join(source, "CMakeLists.txt")) then
        return
    end

    if not hasTool("git") then
        abort("git was not found on PATH, cannot fetch " .. dep.dir)
    end

    local inRepo = os.isdir(absolute(".git")) or os.isfile(absolute(".git"))
    local registered = os.isfile(absolute(".gitmodules"))
        and (io.readfile(absolute(".gitmodules")) or ""):find(dep.dir, 1, true) ~= nil

    if inRepo and registered then
        print("Initialising submodule " .. dep.dir)
        if not run(string.format('git -C "%s" submodule update --init --recursive -- "%s"', rootDir, dep.dir)) then
            abort("submodule init failed for " .. dep.dir)
        end
    else
        print("Cloning " .. dep.url .. " (" .. dep.tag .. ")")
        if
            not run(
                string.format(
                    'git clone --depth 1 --branch %s --recurse-submodules "%s" "%s"',
                    dep.tag,
                    dep.url,
                    source
                )
            )
        then
            abort("clone failed for " .. dep.url)
        end
    end
end

local function build(dep)
    if not hasTool("cmake") then
        abort("cmake was not found on PATH, it is needed to build " .. dep.dir)
    end

    local source = absolute(dep.dir)
    local buildDir = path.join(source, "build")

    local configure = { "cmake", '-S "' .. source .. '"', '-B "' .. buildDir .. '"', "-DCMAKE_BUILD_TYPE=Release" }
    for _, arg in ipairs(dep.cmakeArgs or {}) do
        table.insert(configure, arg)
    end

    if not run(table.concat(configure, " ")) then
        abort("CMake configure failed for " .. dep.dir)
    end
    if not run(string.format('cmake --build "%s" --config Release --parallel', buildDir)) then
        abort("build failed for " .. dep.dir)
    end
    if not run(string.format('cmake --install "%s" --config Release --prefix "%s"', buildDir, installDir(dep))) then
        abort("install failed for " .. dep.dir)
    end
end

--------------------------------------------------------------------------------------------------------------------------
-- Public API

function Dependencies.prepare(force)
    for name, dep in pairs(list) do
        if force then
            ensureSource(dep)
            build(dep)
        elseif systemVersion(dep) then
            print(name .. ": using system install (" .. systemVersion(dep) .. ")")
        elseif isInstalled(dep) then
            print(name .. ": using " .. dep.dir .. "/install")
        else
            ensureSource(dep)
            build(dep)
        end
    end
end

-- Call inside a project to add include paths, library paths and links.
function Dependencies.use(name)
    local dep = list[name] or abort("unknown dependency '" .. tostring(name) .. "'")

    if systemVersion(dep) then
        local flags = os.outputof("pkg-config --cflags " .. dep.pkgConfig)
        local libs = os.outputof("pkg-config --libs " .. dep.pkgConfig)
        buildoptions({ flags })
        linkoptions({ libs })
        return
    end

    includedirs({ path.join(installDir(dep), "include") })
    libdirs({ libDir(dep) })
    links({ dep.library })

    filter("system:linux or system:macosx")
    linkoptions({ "-Wl,-rpath," .. libDir(dep) })
    filter("system:windows")
    postbuildcommands({
        '{COPYFILE} "' .. path.join(installDir(dep), "bin/" .. dep.library .. ".dll") .. '" "%{cfg.targetdir}"',
    })
    filter({})
end

--------------------------------------------------------------------------------------------------------------------------
-- Actions

newaction({
    trigger = "deps",
    description = "Clone and (re)build all dependencies",
    execute = function()
        Dependencies.prepare(true)
    end,
})

newaction({
    trigger = "clean",
    description = "Remove generated files and binaries (use --deps to include dependency builds)",
    execute = function()
        for _, dir in ipairs({ "build", "bin", "obj", ".cache" }) do
            removeDir(dir)
        end
        if _OPTIONS["deps"] then
            for _, dep in pairs(list) do
                removeDir(dep.dir .. "/build")
                removeDir(dep.dir .. "/install")
            end
        end
        print("Done.")
    end,
})

-- Generating project files? Make sure dependencies exist first.
if _ACTION and _ACTION ~= "clean" and _ACTION ~= "deps" and not _OPTIONS["no-deps"] then
    Dependencies.prepare(false)
end
