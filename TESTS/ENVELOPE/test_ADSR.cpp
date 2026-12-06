#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "../SOURCE/ENVELOPE/ADSR.h"

using rd_dsp::ADSR;

TEST_CASE ("ADSR setSustainLevel clamps to kMinLevel", "[ADSR]")
{
    ADSR adsr;
    adsr.setSustainLevel (-3.0f);
    CHECK (adsr.getSustainLevel() == Catch::Approx (ADSR::kMinLevel));
}
