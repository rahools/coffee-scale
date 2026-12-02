#include "app.h"

void app_main(void)
{
#ifdef APP_STREAM_MODE
    app_stream_run();
#else
    app_run();
#endif
}
