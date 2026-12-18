-- SPDX-License-Identifier: MIT
set_project("coost-docs")
set_languages("c++17")
local work = path.absolute("../coost-project")
local build = path.join(work, "build")
set_targetdir(path.join(build, "bin"))
set_objectdir(path.join(build, "obj"))
add_includedirs("../coost/include")
if is_plat("mingw") then
    add_defines("_WIN32_WINNT=0x0600")
end
includes("../coost/src/xmake.lua")

for _, source in ipairs(os.files("snippets/**.cc")) do
    target(path.basename(source) .. "_example")
        set_kind("binary")
        add_deps("libco")
        add_files(source)
        set_rundir("$(projectdir)")
    target_end()
end

target("system_probe")
    set_kind("binary")
    add_deps("libco")
    add_files("scripts/system_probe.cc")
target_end()

target("api_tests")
    add_deps("system_probe", {inherit = false})
    add_defines('DOCS_BUILD="$(plat)-$(arch)-$(mode)"')
    set_kind("binary")
    add_deps("libco")
    add_includedirs(path.join(work, "include"))
    add_files("tests/**.cc")
target_end()

target("runner_probes")
    add_defines('DOCS_BUILD="$(plat)-$(arch)-$(mode)"')
    set_kind("binary")
    set_default(false)
    add_includedirs(path.join(work, "include"))
    add_files("tests/main.cc", "scripts/probes.cc")
target_end()

for _, action in ipairs({"verify", "verify-runner", "docs-pdf", "docs-html", "check-all"}) do
    task(action)
        set_menu {
            usage = "xmake " .. action,
            description = "Run " .. action,
            options = action == "verify" and {
                {nil, "group", "kv", nil, "Select a module or evidence type"}
            } or {}
        }
        on_run(function ()
            import("core.base.option")
            local args = {"-NoProfile", "-File", "scripts/run.ps1", action}
            if action == "verify" and option.get("group") then
                table.insert(args, "-Group")
                table.insert(args, option.get("group"))
            end
            os.execv("pwsh", args)
        end)
    task_end()
end
