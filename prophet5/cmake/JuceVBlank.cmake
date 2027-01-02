# Corrects one fault of JUCE 9.0.4 on Windows, in modules/juce_gui_basics/native/juce_VBlank_windows.cpp.
#
# JUCE has a thread that waits for the monitor with IDXGIOutput::WaitForVBlank and then lets the windows draw. It looks at
# its exit flag only when that call succeeded. If the call fails, the thread never ends, and ~VBlankThread waits for it
# without a limit: closing the plugin's window stops the host, and the application stays in memory. Nothing is drawn either.
# Corrected, a failed call is followed by a pause of 15 ms and then by the same steps as a successful one.
function(p5_correct_juce_vblank)
    get_target_property(dir juce::juce_gui_basics INTERFACE_JUCE_MODULE_PATH)
    if(NOT dir)
        get_target_property(dir juce_gui_basics INTERFACE_JUCE_MODULE_PATH)
    endif()
    set(file "${dir}/juce_gui_basics/native/juce_VBlank_windows.cpp")
    file(READ "${file}" text)
    string(REPLACE "\r\n" "\n" text "${text}")
    if(text MATCHES "Corrected for Prophet-5")
        return()
    endif()
    set(old [[            if (output->WaitForVBlank() == S_OK)
            {
                const auto now = Time::getMillisecondCounterHiRes();

                if (now - lastVBlankEvent.exchange (now) < 1.0)
                    sleep (1);

                const auto stateToRead = state.fetch_or (flagPaintPending);

                if ((stateToRead & flagExit) != 0)
                    return;

                if ((stateToRead & flagPaintPending) != 0)
                    continue;

                triggerAsyncUpdate();
            }
            else
            {
                sleep (1);
            }
]])
    set(new [[            // Corrected for Prophet-5: the exit flag counts when the call fails, too, and the windows are still drawn.
            if (output->WaitForVBlank() != S_OK && (state.load() & flagExit) == 0)
                sleep (15);

            const auto now = Time::getMillisecondCounterHiRes();

            if (now - lastVBlankEvent.exchange (now) < 1.0)
                sleep (1);

            const auto stateToRead = state.fetch_or (flagPaintPending);

            if ((stateToRead & flagExit) != 0)
                return;

            if ((stateToRead & flagPaintPending) != 0)
                continue;

            triggerAsyncUpdate();
]])
    string(FIND "${text}" "${old}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "${file} is not the one of JUCE 9.0.4")
    endif()
    string(REPLACE "${old}" "${new}" text "${text}")
    file(WRITE "${file}" "${text}")
    message(STATUS "JUCE's vertical blank thread corrected")
endfunction()
