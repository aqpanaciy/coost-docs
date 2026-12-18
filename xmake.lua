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

target("append_example")
    set_kind("binary")
    add_deps("libco")
    add_files("snippets/strings/append.cc")
target_end()

target("api_tests")
    set_kind("binary")
    add_deps("libco")
    add_includedirs(path.join(work, "include"))
    add_files("tests/**.cc")
target_end()

for _, action in ipairs({"verify", "docs-pdf", "docs-html", "check-all"}) do
    task(action)
        set_menu {usage = "xmake " .. action, description = "Run " .. action}
        on_run(function ()
            os.execv("pwsh", {"-NoProfile", "-File", "scripts/run.ps1", action})
        end)
    task_end()
end
