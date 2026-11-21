set_project("nes-bench")
set_xmakever("3.0.0")
add_rules("mode.release")
set_languages("c11")
set_warnings("allextra")
add_cflags("/utf-8", {tools = "cl"})

option("expansion_audio", {default = false, showmenu = true,
       description = "Enable cartridge audio in ref and streaming profiles"})

local function profile(name, depth, half, stream, prg, chr, handheld)
    for _, timing in ipairs({false, true}) do
        target("nes-bench-" .. name .. (timing and "-time" or ""), function()
            set_kind("binary")
            set_default(not timing and (name == "ref" or name == "mcu"))
            add_includedirs(".", "../inc")
            add_files("../src/**.c", "main.c")
            add_defines("_CRT_SECURE_NO_WARNINGS", {tools = "cl"})
            local probes = timing and "0" or "1"
            add_defines("NES_TEST_MODE=" .. probes, "NES_TEST_PROFILE=" .. probes,
                        "NES_ENABLE_SOUND=1", "NES_USE_FS=1", "NES_ENABLE_HEAVY_MAPPERS=1",
                        "NES_ENABLE_PLANE1_MAPPERS=1", "NES_ENABLE_PLANE2_MAPPERS=1",
                        "NES_ENABLE_EXPANSION_AUDIO=" .. ((handheld or has_config("expansion_audio")) and "1" or "0"),
                        "NES_COLOR_DEPTH=" .. depth, "NES_RAM_LACK=" .. half,
                        "NES_USE_SRAM=" .. (stream and "0" or "1"),
                        "NES_ROM_STREAM=" .. (stream and "1" or "0"),
                        "NES_FRAME_SKIP=" .. (stream and "1" or "0"))
            if stream then
                add_defines("NES_PRG_CACHE_SLOTS=" .. prg, "NES_CHR_CACHE_SLOTS=" .. chr)
            end
            set_targetdir("out/bin")
        end)
    end
end

profile("ref",      32, 0, false)
profile("resident", 16, 0, false, nil, nil, true)
profile("mcu",       16, 1, true, 6, 12)
profile("mcu-prg",   16, 1, true, 8, 12)
profile("mcu-chr",   16, 1, true, 6, 32)
profile("mcu-cache", 16, 1, true, 8, 32)
-- Hold streaming, skip, SRAM and cache size constant in the framebuffer RAM comparison.
profile("mcu-565-full",  16, 0, true, 6, 12)
profile("mcu-8888-half", 32, 1, true, 6, 12)
profile("mcu-8888-full", 32, 0, true, 6, 12)
