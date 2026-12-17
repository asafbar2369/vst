#pragma once
// The D-50's 32 reverb types as the Owner's Manual names them (shortened to fit the display).
// Types 1..16 are built into the machine; 17..32 travel with each bank's reverb data.
namespace dc
{
inline constexpr const char* kReverbNames[32] = {
    "Small Hall", "Medium Hall", "Large Hall", "Chapel", "Box", "Metal Room", "Small Room", "Medium Room",
    "Med-Large Room", "Large Room", "Delay 102", "Cross 180", "Cross 224", "Cross 148/296", "Short Gate", "Long Gate",
    "Bright Hall", "Large Cave", "Steel Pan", "Delay 248", "Delay 338", "Cross 157", "Cross 252", "Cross 274/137",
    "Gate", "Rev Gate 360", "Rev Gate 480", "Slap S", "Slap M", "Slap L", "Twisted Space", "Space"
};
} // namespace dc
