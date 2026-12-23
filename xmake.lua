-- SPDX-License-Identifier: MIT
set_project("coost-docs")
set_languages("c++17")
local work = path.absolute("../coost-project")
local build = path.join(work, "build")
if is_plat("linux") then
    build = path.join(build, "linux", get_config("toolchain") or "gcc", get_config("mode") or "release")
end
set_targetdir(path.join(build, "bin"))
set_objectdir(path.join(build, "obj"))
add_includedirs("../coost/include")
if is_plat("windows") then
    add_cxflags("/utf-8", "/EHsc")
elseif is_plat("mingw") then
    add_defines("_WIN32_WINNT=0x0600")
end
-- Apply one runtime and optimization policy to coost, gen and all callers.
if is_mode("debug", "asan") then
    if is_plat("windows") then
        -- Embed symbols in each object without a shared compiler PDB.
        add_cxflags("/Z7", {force = true})
        add_ldflags("/DEBUG:FULL", "/INCREMENTAL:NO", {force = true})
    else
        set_symbols("debug")
    end
    set_optimize("none")
    if is_mode("asan") then
        set_runtimes("MD")
        add_cxflags("/fsanitize=address", {force = true})
    else
        add_defines("_DEBUG")
        if is_plat("windows") then
            -- coost stores a trivially destructible timer iterator in raw storage.
            set_runtimes("MDd")
            add_defines("_ITERATOR_DEBUG_LEVEL=0")
            add_cxflags("/RTC1", {force = true})
        else
            add_defines("_GLIBCXX_ASSERTIONS")
        end
    end
elseif is_mode("release") then
    set_optimize("fast")
    add_defines("NDEBUG")
    if is_plat("windows") then set_runtimes("MD") end
end
includes("../coost/src/xmake.lua")
includes("../coost/gen/xmake.lua")

local generated = path.join(build, "generated")
local function generate_header(name, basename, use_std)
    target(name)
        set_kind("phony")
        set_default(false)
        set_policy("build.fence", true)
        add_deps("gen")
        on_build(function (target)
            import("core.project.depend")
            local tool = path.absolute(target:dep("gen"):targetfile())
            local schema = path.absolute("schema/" .. basename .. ".proto")
            local header = path.join(generated, basename .. ".h")
            depend.on_changed(function ()
                os.mkdir(generated)
                -- A parse failure can return zero without producing a header.
                if os.isfile(header) then os.rm(header) end
                os.vrunv(tool, use_std and {schema, "-std"} or {schema}, {curdir = generated})
                assert(os.isfile(header), "Missing " .. header)
            end, {dependfile = header .. ".d", files = {schema, tool},
                  changed = not os.isfile(header) or target:is_rebuilt()})
        end)
    target_end()
end

generate_header("order_header", "orders", false)
generate_header("record_header", "records", true)

local function use_orders()
    add_deps("order_header")
    add_includedirs(generated)
end

for _, source in ipairs(os.files("snippets/**.cc")) do
    target(path.basename(source) .. "_example")
        set_kind("binary")
        add_deps("libco")
        add_files(source)
        if path.basename(source) == "orders" then
            use_orders()
            add_includedirs("service")
            add_files("service/*.cc")
        end
        set_rundir("$(projectdir)")
    target_end()
end

if is_mode("debug", "asan") then
    target("npos_probe")
        set_kind("binary")
        add_defines("COOST_DOCS_NPOS_ADDRESS")
        add_files("scripts/npos_probe.cc")
        add_deps("libco")
    target_end()
end

if is_mode("asan") then
    target("asan_probe")
        set_kind("binary")
        add_files("scripts/asan_probe.cc")
    target_end()
end

target("system_probe")
    set_kind("binary")
    add_deps("libco")
    add_files("scripts/system_probe.cc")
target_end()

target("api_tests")
    use_orders()
    add_deps("record_header")
    add_files("service/*.cc")
    add_includedirs("snippets/network", "service")
    add_deps("system_probe", "palette_example", "checks_example", "assembly_example", {inherit = false})
    add_defines('DOCS_BUILD="$(plat)-$(arch)-$(mode)"')
    set_kind("binary")
    add_deps("libco")
    add_includedirs(path.join(work, "include"))
    add_files("tests/**.cc")
    if is_plat("linux") then
        -- These fixtures use Windows handles or the CreateProcess helper.
        remove_files("tests/system/file_paths.cc", "tests/system/file_owners.cc",
                     "tests/system/native.cc", "tests/system/platform.cc",
                     "tests/system/configuration.cc", "tests/system/diagnostics.cc",
                     "tests/system/process.cc", "tests/tools/programs.cc")
    end
target_end()

if is_mode("debug") then
    target("heob_probe")
        set_kind("binary")
        set_default(false)
        add_files("scripts/heob_probe.cc")
    target_end()
end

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
