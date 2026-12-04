# ------------------------------------------------------------------ RNNoise (BSD-3)
# Vendored xiph/rnnoise v0.1.1 with a tiny patch replacing C VLAs (MSVC compatibility).
add_library(ethereal_rnnoise STATIC
    rnnoise/src/denoise.c
    rnnoise/src/rnn.c
    rnnoise/src/rnn_data.c
    rnnoise/src/rnn_reader.c
    rnnoise/src/pitch.c
    rnnoise/src/kiss_fft.c
    rnnoise/src/celt_lpc.c)
target_include_directories(ethereal_rnnoise PUBLIC rnnoise/include PRIVATE rnnoise/src)
target_compile_definitions(ethereal_rnnoise PRIVATE _USE_MATH_DEFINES RNNOISE_BUILD)
if (MSVC)
    target_compile_options(ethereal_rnnoise PRIVATE /W0)
else()
    target_compile_options(ethereal_rnnoise PRIVATE -w)
endif()
set_target_properties(ethereal_rnnoise PROPERTIES POSITION_INDEPENDENT_CODE ON FOLDER "ThirdParty")

# ------------------------------------------------------------------ Shine MP3 encoder (LGPL-2)
add_library(ethereal_shine STATIC
    shine/src/lib/bitstream.c
    shine/src/lib/huffman.c
    shine/src/lib/l3bitstream.c
    shine/src/lib/l3loop.c
    shine/src/lib/l3mdct.c
    shine/src/lib/l3subband.c
    shine/src/lib/layer3.c
    shine/src/lib/reservoir.c
    shine/src/lib/tables.c)
target_include_directories(ethereal_shine PUBLIC shine/src/lib)
if (MSVC)
    target_compile_definitions(ethereal_shine PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS inline=__inline)
    target_compile_options(ethereal_shine PRIVATE /W0)
else()
    target_compile_options(ethereal_shine PRIVATE -w)
endif()
set_target_properties(ethereal_shine PROPERTIES POSITION_INDEPENDENT_CODE ON FOLDER "ThirdParty")
