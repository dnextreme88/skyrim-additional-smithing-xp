set_xmakever("3.0.0")

-- lets the plugin read the .ini files MCM Helper writes
set_config("commonlib_ini", true)

includes("lib/commonlibsse-ng")

set_project("AdditionalSmithingXP")
set_version("1.0.0")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("allextra")

add_rules("mode.debug", "mode.releasedbg")
set_defaultmode("releasedbg")

target("AdditionalSmithingXP")
    add_deps("commonlibsse-ng")
    add_rules("commonlibsse-ng.plugin", {
        name = "AdditionalSmithingXP",
        author = "dnextreme88",
        description = "Configurable Smithing XP for tanning, smelting and mining"
    })
    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")

    -- drop the finished DLL into mod/, so that folder is ready to install
    after_build(function(target)
        local plugins = path.join(os.projectdir(), "mod", "SKSE", "Plugins")
        os.mkdir(plugins)
        os.cp(target:targetfile(), plugins)
    end)
