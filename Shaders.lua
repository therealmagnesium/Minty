---@diagnostic disable: undefined-global
-- Shaders.lua
--
-- Compiles GLSL to SPIR-V with glslc (Arch: `sudo pacman -S shaderc`). Two ways in, one definition:
--
--   1. Shaders.add_build_rules()   call it inside a project. The generated makefile (or Visual Studio
--                                  project) then compiles each shader as part of the normal build, and
--                                  only the ones whose .glsl changed.
--   2. premake5 compile-shaders    compiles everything right now, without building any C code.
--
-- The stage comes from the file name:  Name.vs.glsl = vertex,  Name.fs.glsl = fragment,  Name.cs.glsl = compute.
-- A .glsl file without one of those suffixes (e.g. Lighting.inc.glsl) is ignored: it is not a shader.
-- Output:  <output_dir>/Name.vs.spv

Shaders = {}

Shaders.source_dir = "Minty/source/Shaders"
Shaders.output_dir = "Minty/source/Shaders/Compiled"
Shaders.stages = {
	vs = "vertex",
	fs = "fragment",
	cs = "compute",
}

local rootDir = _MAIN_SCRIPT_DIR

local function sortedSuffixes()
	local suffixes = {}
	for suffix in pairs(Shaders.stages) do
		table.insert(suffixes, suffix)
	end
	table.sort(suffixes)
	return suffixes
end

-- "Blinn-Phong.vs.glsl" -> "vertex", "Lighting.inc.glsl" -> nil
local function stageOf(fileName)
	local suffix = fileName:match("%.(%a+)%.glsl$")
	return suffix and Shaders.stages[suffix] or nil
end

--------------------------------------------------------------------------------------------------------------------------
-- 1. Build rules

function Shaders.add_build_rules()
	-- Commands run from the workspace's build folder, so give them a path relative to it. That way a
	-- renamed or moved repository cannot make an old makefile write into the old location.
	local absoluteOutputDir = path.join(rootDir, Shaders.output_dir)
	local buildDir = premake.api.scope.project.location
	local outputDir = path.getrelative(buildDir, absoluteOutputDir)

	files({ path.join(Shaders.source_dir, "*.glsl") })

	for _, suffix in ipairs(sortedSuffixes()) do
		local stage = Shaders.stages[suffix]

		filter("files:**." .. suffix .. ".glsl")
		buildmessage("Compiling %{file.name} (" .. stage .. ")")
		buildcommands({
			'{MKDIR} "' .. outputDir .. '"',
			"glslc -fshader-stage=" .. stage .. ' "%{file.relpath}" -o "' .. outputDir .. '/%{file.basename}.spv"',
		})
		buildoutputs({ absoluteOutputDir .. "/%{file.basename}.spv" }) -- premake makes this relative itself
	end

	filter({})
end

-- Commands for a project's postbuildcommands: copy the compiled shaders into `destination`.
-- Copies file by file on purpose. `cp -r Compiled Shaders` nests Compiled/ inside Shaders/ once Shaders/
-- already exists, which leaves the program loading the stale files from the first build.
function Shaders.copy_commands(destination)
	local absoluteOutputDir = path.join(rootDir, Shaders.output_dir)
	local outputDir = path.getrelative(premake.api.scope.project.location, absoluteOutputDir)

	local commands = { '{MKDIR} "' .. destination .. '"' }
	for _, file in ipairs(os.matchfiles(path.join(rootDir, Shaders.source_dir, "*.glsl"))) do
		local name = path.getname(file)
		if stageOf(name) then
			table.insert(
				commands,
				'{COPYFILE} "' .. outputDir .. "/" .. path.getbasename(name) .. '.spv" "' .. destination .. '/"'
			)
		end
	end
	return commands
end

--------------------------------------------------------------------------------------------------------------------------
-- 2. Action

local function hasGlslc()
	local _, code = os.outputof("glslc --version")
	return code == 0
end

local function compileAll()
	if not hasGlslc() then
		error("Shaders: 'glslc' was not found on PATH (Arch: sudo pacman -S shaderc)", 0)
	end

	local sourceDir = path.join(rootDir, Shaders.source_dir)
	local outputDir = path.join(rootDir, Shaders.output_dir)
	os.mkdir(outputDir)

	local compiled, failed = 0, 0
	for _, file in ipairs(os.matchfiles(path.join(sourceDir, "*.glsl"))) do
		local name = path.getname(file)
		local stage = stageOf(name)

		if stage then
			local output = path.join(outputDir, path.getbasename(name) .. ".spv")
			local command = string.format('glslc -fshader-stage=%s "%s" -o "%s"', stage, file, output)
			print(string.format("Compiling %s (%s)", name, stage))

			local ok = os.execute(command)
			if ok == true or ok == 0 then
				compiled = compiled + 1
			else
				failed = failed + 1
			end
		else
			print("Skipping " .. name .. " (no .vs/.fs/.cs suffix: treated as an include)")
		end
	end

	print(string.format("Shaders: %d compiled, %d failed -> %s", compiled, failed, Shaders.output_dir))
	if failed > 0 then
		error(string.format("Shaders: %d shader(s) failed to compile", failed), 0)
	end
end

newaction({
	trigger = "compile-shaders",
	description = "Compile every GLSL shader in " .. Shaders.source_dir .. " to SPIR-V",
	execute = compileAll,
})
