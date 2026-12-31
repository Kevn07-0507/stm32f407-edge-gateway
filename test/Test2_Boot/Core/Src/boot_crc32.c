#include "boot_crc32.h"
#include "boot_layout.h"

uint32_t boot_crc32_iso_hdlc(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFUL;
    uint32_t i;
    uint8_t bit;

    if (data == 0)
    {
        return 0U;
    }

    for (i = 0U; i < len; ++i)
    {
        crc ^= (uint32_t)data[i];

        for (bit = 0U; bit < 8U; ++bit)
        {
            if ((crc & 1U) != 0U)
            {
                crc = (crc >> 1) ^ 0xEDB88320UL;
            }
            else
            {
                crc >>= 1;
            }
        }
    }

    return crc ^ 0xFFFFFFFFUL;
}