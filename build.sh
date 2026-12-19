#!/usr/bin/env bash
#'ec' = Exit Code

config="release"
ec_invalid_config=1

ask-config() {
    read -p "Enter 'Minty' build configuration (debug | release): " config
}

build-projects() {
    ask-config

    case "${config}" in
    "debug" | "release")
        premake5 gmake
        make all -C build config="${config}"
        echo "Finished building projects..."
        ;;
    *)
        echo "Invalid config entered: '${config}'"
        echo "Exiting build script with exit code ${ec_invalid_config}"
        exit "${ec_invalid_config}"
        ;;
    esac

}

export-compile-commands() {
    premake5 compilecommands --cc-config="${config^}"
    echo "Premako5 exported to 'compile_commands.json' successfully"
}

run-sandbox() {
    ask-config

    local path="bin/${config^}/Sandbox"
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
