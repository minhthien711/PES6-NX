/* PES6 installation metadata for the fixed C:\PES6 deployment.
 * Included after horizon_registry.h. Synthesizes Software\KONAMIPES6\PES6
 * (installdir, fallback installfrom/lang_e) and mirrors imported code/lang_*
 * values to an existing 32-bit Wow6432Node view.
 */
#ifndef PES13_REGISTRY_H
#define PES13_REGISTRY_H

#ifndef HORIZON_REG_DWORD
#define HORIZON_REG_DWORD 4u
#endif

static inline unsigned int pes13_registry_copy_metadata(struct horizon_reg *reg,
                                                       const struct horizon_reg_key *from,
                                                       struct horizon_reg_key *to)
{
    static const unsigned short names[8][12] = {
        {'c','o','d','e'},
        {'i','n','s','t','a','l','l','f','r','o','m'},
        {'l','a','n','g','_','e'},
        {'l','a','n','g','_','v'},
        {'l','a','n','g','_','g'},
        {'l','a','n','g','_','i'},
        {'l','a','n','g','_','s'},
        {'l','a','n','g','_','p'}
    };
    static const unsigned int lengths[] = {8, 22, 12, 12, 12, 12, 12, 12};
    unsigned int i, index, status;
    for (i = 0; i < 8; i++)
    {
        struct horizon_reg_value *value = horizon_reg_find_value(from, names[i], lengths[i], &index);
        if (!value) continue;
        status = horizon_reg_set_value(reg, to, names[i], lengths[i],
                                       value->type, value->data, value->len);
        if (status) return status;
    }
    return HORIZON_REG_SUCCESS;
}

static inline unsigned int pes13_registry_install(struct horizon_reg *reg,
                                                  struct horizon_reg_key *machine,
                                                  int enabled, unsigned int *views)
{
    static const unsigned short value_name[] = {'i','n','s','t','a','l','l','d','i','r'};
    static const unsigned short install_from_name[] = {'i','n','s','t','a','l','l','f','r','o','m'};
    static const unsigned short lang_e_name[] = {'l','a','n','g','_','e'};
    static const unsigned short install_dir[] = {'C',':','\\','P','E','S','6','\\',0};
    static const unsigned char dword_one[4] = {1, 0, 0, 0};
    static const unsigned short wow_path[] = {
        'S','o','f','t','w','a','r','e','\\','W','o','w','6','4','3','2','N','o','d','e'
    };
    struct horizon_reg_key *key, *native, *wow = NULL;
    unsigned int status, index;
    *views = 0;
    if (!enabled) return HORIZON_REG_SUCCESS;

    {
        static const char com_seed[] =
            "WINE REGISTRY Version 2\n"
            "[Software\\\\Classes\\\\CLSID\\\\{47D4D946-62E8-11CF-93BC-444553540000}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{3901CC3F-84B5-4FA4-BA35-AA8172B8A09B}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{B0210780-89CD-11D0-AF08-00A0C925CD16}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{E4BCAC13-7F99-4908-9A8E-74E3BF24B6E1}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{FEA4300C-7959-4147-B26A-2377B9E7A91D}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{11AB3EC0-25EC-11D1-A4D8-00C04FC28ACA}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{BCDE0395-E52F-467C-8E3D-C4579291692E}\\\\InprocServer32]\n"
            "@=\"mmdevapi.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{47D4D946-62E8-11CF-93BC-444553540000}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{3901CC3F-84B5-4FA4-BA35-AA8172B8A09B}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{B0210780-89CD-11D0-AF08-00A0C925CD16}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{E4BCAC13-7F99-4908-9A8E-74E3BF24B6E1}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{FEA4300C-7959-4147-B26A-2377B9E7A91D}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{11AB3EC0-25EC-11D1-A4D8-00C04FC28ACA}\\\\InprocServer32]\n"
            "@=\"dsound.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{D2AC2892-B39B-11D1-8704-00600893B1BD}\\\\InprocServer32]\n"
            "@=\"dmloader.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{D2AC2892-B39B-11D1-8704-00600893B1BD}\\\\InprocServer32]\n"
            "@=\"dmloader.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{9301E380-1F22-11D3-8226-D2FA76255D47}\\\\InprocServer32]\n"
            "@=\"dmloader.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{9301E380-1F22-11D3-8226-D2FA76255D47}\\\\InprocServer32]\n"
            "@=\"dmloader.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{D2AC2881-B39B-11D1-8704-00600893B1BD}\\\\InprocServer32]\n"
            "@=\"dmime.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{D2AC2881-B39B-11D1-8704-00600893B1BD}\\\\InprocServer32]\n"
            "@=\"dmime.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{D2AC2882-B39B-11D1-8704-00600893B1BD}\\\\InprocServer32]\n"
            "@=\"dmime.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{D2AC2882-B39B-11D1-8704-00600893B1BD}\\\\InprocServer32]\n"
            "@=\"dmime.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{636B9F10-0C7D-11D1-95B2-0020AFDC7421}\\\\InprocServer32]\n"
            "@=\"dmusic.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{636B9F10-0C7D-11D1-95B2-0020AFDC7421}\\\\InprocServer32]\n"
            "@=\"dmusic.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{480FF4B0-28B2-11D1-BEF7-00C04FBF8FEF}\\\\InprocServer32]\n"
            "@=\"dmusic.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{480FF4B0-28B2-11D1-BEF7-00C04FBF8FEF}\\\\InprocServer32]\n"
            "@=\"dmusic.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{58C2B4D0-46E7-11D1-89AC-00A0C9054129}\\\\InprocServer32]\n"
            "@=\"dmsynth.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{58C2B4D0-46E7-11D1-89AC-00A0C9054129}\\\\InprocServer32]\n"
            "@=\"dmsynth.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{AEC17CE3-A514-11D1-AFA6-00AA0024D8B6}\\\\InprocServer32]\n"
            "@=\"dmsynth.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{AEC17CE3-A514-11D1-AFA6-00AA0024D8B6}\\\\InprocServer32]\n"
            "@=\"dmsynth.dll\"\n"
            "\"ThreadingModel\"=\"Both\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{00021400-0000-0000-C000-000000000046}\\\\InprocServer32]\n"
            "@=\"shell32.dll\"\n"
            "\"ThreadingModel\"=\"Apartment\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{00021400-0000-0000-C000-000000000046}\\\\InprocServer32]\n"
            "@=\"shell32.dll\"\n"
            "\"ThreadingModel\"=\"Apartment\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{20D04FE0-3AEA-1069-A2D8-08002B30309D}\\\\InprocServer32]\n"
            "@=\"shell32.dll\"\n"
            "\"ThreadingModel\"=\"Apartment\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{20D04FE0-3AEA-1069-A2D8-08002B30309D}\\\\InprocServer32]\n"
            "@=\"shell32.dll\"\n"
            "\"ThreadingModel\"=\"Apartment\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{450D8FBA-AD25-11D0-98A8-0800361B1103}\\\\InprocServer32]\n"
            "@=\"shell32.dll\"\n"
            "\"ThreadingModel\"=\"Apartment\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{450D8FBA-AD25-11D0-98A8-0800361B1103}\\\\InprocServer32]\n"
            "@=\"shell32.dll\"\n"
            "\"ThreadingModel\"=\"Apartment\"\n"
            "[Software\\\\Classes\\\\CLSID\\\\{F3364BA0-65B9-11CE-A9BA-00AA004AE837}\\\\InprocServer32]\n"
            "@=\"shell32.dll\"\n"
            "\"ThreadingModel\"=\"Apartment\"\n"
            "[Software\\\\Classes\\\\Wow6432Node\\\\CLSID\\\\{F3364BA0-65B9-11CE-A9BA-00AA004AE837}\\\\InprocServer32]\n"
            "@=\"shell32.dll\"\n"
            "\"ThreadingModel\"=\"Apartment\"\n";
        unsigned int com_errors = 0;
        status = horizon_reg_load(reg, machine, com_seed, sizeof(com_seed) - 1, &com_errors);
        if (status) return status;
    }

    key = horizon_reg_create_ascii(reg, machine, "Software\\KONAMIPES6\\PES6");
    if (!key) return HORIZON_REG_NO_MEMORY;
    status = horizon_reg_set_value(reg, key, value_name, sizeof(value_name),
                                   HORIZON_REG_SZ, install_dir, sizeof(install_dir));
    if (status) return status;
    if (!horizon_reg_find_value(key, install_from_name, sizeof(install_from_name), &index))
    {
        status = horizon_reg_set_value(reg, key, install_from_name, sizeof(install_from_name),
                                       HORIZON_REG_SZ, install_dir, sizeof(install_dir));
        if (status) return status;
    }
    if (!horizon_reg_find_value(key, lang_e_name, sizeof(lang_e_name), &index))
    {
        status = horizon_reg_set_value(reg, key, lang_e_name, sizeof(lang_e_name),
                                       HORIZON_REG_DWORD, dword_one, sizeof(dword_one));
        if (status) return status;
    }
    native = key;
    *views = 1;

    status = horizon_reg_open(reg, machine, wow_path, sizeof(wow_path), 0, &wow);
    if (status == HORIZON_REG_NAME_NOT_FOUND) return HORIZON_REG_SUCCESS;
    if (status) return status;
    key = horizon_reg_create_ascii(reg, wow, "KONAMIPES6\\PES6");
    status = key ? horizon_reg_set_value(reg, key, value_name, sizeof(value_name),
                                         HORIZON_REG_SZ, install_dir, sizeof(install_dir))
                 : HORIZON_REG_NO_MEMORY;
    if (!status) status = pes13_registry_copy_metadata(reg, native, key);
    horizon_reg_release(reg, wow);
    if (!status) *views = 2;
    return status;
}

#endif
