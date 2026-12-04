# Builds every Ethereal effect as its own VST3 plug-in.
# All plug-ins share the same DSP + editor code that the app uses.

function(ethereal_add_effect_plugin effectId productName pluginCode)
    set(target "EtherealFX_${effectId}")

    juce_add_plugin(${target}
        PRODUCT_NAME "${productName}"
        COMPANY_NAME "Ethereal Audio"
        COMPANY_WEBSITE "https://github.com/"
        BUNDLE_ID "com.etherealaudio.${effectId}"
        VERSION ${PROJECT_VERSION}
        ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/branding/ethereal_icon_1024.png
        PLUGIN_MANUFACTURER_CODE Ethr
        PLUGIN_CODE ${pluginCode}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Fx
        COPY_PLUGIN_AFTER_BUILD FALSE
        FORMATS VST3)

    target_sources(${target} PRIVATE
        ${ETHEREAL_DSP_SOURCES}
        ${ETHEREAL_UI_COMMON_SOURCES}
        Source/Plugin/EffectPluginProcessor.cpp
        Source/Plugin/EffectPluginEditor.cpp)

    target_include_directories(${target} PRIVATE Source)

    target_compile_definitions(${target} PRIVATE
        ETHEREAL_EFFECT_ID="${effectId}"
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(${target}
        PRIVATE
            EtherealAssets
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    set_target_properties(${target} PROPERTIES FOLDER "Plugins")
endfunction()

# id        product name                     4-char code
ethereal_add_effect_plugin(eq      "Ethereal EQ"                EtEq)
ethereal_add_effect_plugin(comp    "Ethereal Compressor"        EtCp)
ethereal_add_effect_plugin(gate    "Ethereal Noise Gate"        EtGt)
ethereal_add_effect_plugin(deess   "Ethereal De-Esser"          EtDs)
ethereal_add_effect_plugin(limit   "Ethereal Limiter"           EtLm)
ethereal_add_effect_plugin(verb    "Ethereal Reverb"            EtRv)
ethereal_add_effect_plugin(delay   "Ethereal Delay"             EtDl)
ethereal_add_effect_plugin(chorus  "Ethereal Chorus"            EtCh)
ethereal_add_effect_plugin(satur   "Ethereal Saturation"        EtSt)
ethereal_add_effect_plugin(pitch   "Ethereal Pitch Shifter"     EtPs)
ethereal_add_effect_plugin(radio   "Ethereal Radio"             EtRd)
ethereal_add_effect_plugin(tune    "Ethereal Tune"              EtTn)

add_custom_target(EtherealAllPlugins)
foreach(fx eq comp gate deess limit verb delay chorus satur pitch radio tune)
    add_dependencies(EtherealAllPlugins EtherealFX_${fx}_VST3)
endforeach()
