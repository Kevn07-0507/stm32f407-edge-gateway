#include "boot_flash.h"
#include "boot_layout.h"

static void boot_flash_clear_flags(void)
{
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP   |
                           FLASH_FLAG_OPERR |
                           FLASH_FLAG_WRPERR |
                           FLASH_FLAG_PGAERR |
                           FLASH_FLAG_PGPERR |
                           FLASH_FLAG_PGSERR);
}

HAL_StatusTypeDef boot_flash_erase_sector(uint32_t sector)
{
    FLASH_EraseInitTypeDef erase;
    uint32_t sector_error = 0U;
    HAL_StatusTypeDef st;

    /* 扇区 0-3 是 Boot，不能擦；只允许元数据和 App A/B 槽 */
    if ((sector < BOOT_META_SECTOR) || (sector > APP_B_SECTOR))
    {
        return HAL_ERROR;
    }

    st = HAL_FLASH_Unlock();
    if (st != HAL_OK)
    {
        return st;
    }

    boot_flash_clear_flags();

    erase.TypeErase    = FLASH_TYPEERASE_SECTORS;
    erase.Banks        = FLASH_BANK_1;
    erase.Sector       = sector;
    erase.NbSectors    = 1U;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;   /* 2.7V ~ 3.6V */

    st = HAL_FLASHEx_Erase(&erase, &sector_error);

    (void)HAL_FLASH_Lock();
    return st;
}

HAL_StatusTypeDef boot_flash_program_bytes(uint32_t addr,
                                           const uint8_t *data,
                                           uint32_t len)
{
    uint32_t i;
    HAL_StatusTypeDef st;
    const uint8_t *flash;

    if ((data == 0) || (len == 0U))
    {
        return HAL_ERROR;
    }

    /* 只允许写元数据或 App A/B 槽，禁止写 Boot 区 */
    if ((addr < BOOT_META_ADDR) ||
    (addr > (APP_B_ADDR + APP_B_SIZE)) ||
    (len > ((APP_B_ADDR + APP_B_SIZE) - addr)))
    {
        return HAL_ERROR;
    }

    st = HAL_FLASH_Unlock();
    if (st != HAL_OK)
    {
        return st;
    }

    boot_flash_clear_flags();

    for (i = 0U; i < len; ++i)
    {
        st = HAL_FLASH_Program(FLASH_TYPEPROGRAM_BYTE,
                               addr + i,
                               (uint64_t)data[i]);
        if (st != HAL_OK)
        {
            break;
        }
    }
    /* 写后逐字节读回比较，确认 Flash 实际内容与源数据一致 */
    if (st == HAL_OK)
    {
        flash = (const uint8_t *)(uintptr_t)addr;
        for (i = 0U; i < len; ++i)
        {
            if (flash[i] != data[i])
            {
                st = HAL_ERROR;
                break;
            }
        }
    }
    

    (void)HAL_FLASH_Lock();
    return st;
}