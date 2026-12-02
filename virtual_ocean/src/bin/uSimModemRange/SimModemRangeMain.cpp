#include "MOOS/libMOOS/MOOSLib.h"
#include "MOOS/libMOOS/Utils/MOOSUtils.h"
#include "SimModemRange.h"

int main(int argc, char* argv[])
{
    const char* sMissionFile = "uSimModemRange.moos";

    if (argc > 1)
    {
        sMissionFile = argv[1];
    }

    CSimModemRange uSimModemRange;

    uSimModemRange.Run("uSimModemRange", sMissionFile);

    return 0;
}
