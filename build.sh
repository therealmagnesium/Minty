#!/usr/bin/env bash

build-projects() {
	premake5 gmake
	make all -C build config=release
	echo "Finished building projects..."
}

export-compile-commands() {
	premake5 compilecommands --cc-config=Release
	echo "Premako5 exported to 'compile_commands.json' successfully"
}

run-sandbox() {
	local path="bin/Release/Sandbox"
	local app_name="Sandbox"
	echo "Running ${path}..."
	./"${path}/${app_name}"
}

compile-shaders() {
	premake5 compile-shaders
}

clean() {
	premake5 clean
}

case "$1" in
"clean")
	clean
	exit
	;;
"run-sandbox")
	run-sandbox
	exit
	;;
"export-compile-commands")
	export-compile-commands
	exit
	;;
"compile-shaders")
	compile-shaders
	exit
	;;
*)
	build-projects
	export-compile-commands
	exit
	;;
esac
