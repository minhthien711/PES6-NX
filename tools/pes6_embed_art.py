"""C49: Embed locked PES6 launcher background, blur, and icon directly into the NRO."""

from pathlib import Path
import zlib

EMBED_ART_VERSION = '0.1.0-C49-ART'

EXPECTED_SIZES = {
    'background.rgba': 1280 * 720 * 4,
    'blur.rgba': 1280 * 720 * 4,
    'icon.rgba': 256 * 256 * 4,
}


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected C49 embed-art source anchor: {old[:100]}')
    return text.replace(old, new, 1)


def prepare_compressed_art(art_dir, out_dir):
    """Validate RGBA assets and write zlib-compressed blobs for .incbin embedding."""
    art_dir = Path(art_dir)
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    mapping = {
        'background.rgba': 'pes6_art_bg.z',
        'blur.rgba': 'pes6_art_blur.z',
        'icon.rgba': 'pes6_art_icon.z',
    }
    outputs = {}
    for src_name, dst_name in mapping.items():
        src = art_dir / src_name
        if not src.is_file():
            raise FileNotFoundError(f'Missing embedded artwork input: {src}')
        raw = src.read_bytes()
        expected = EXPECTED_SIZES[src_name]
        if len(raw) != expected:
            raise ValueError(f'Unexpected size for {src}: got {len(raw)}, expected {expected}')
        compressed = zlib.compress(raw, 9)
        dst = out_dir / dst_name
        dst.write_bytes(compressed)
        outputs[src_name] = dst.as_posix()
    return outputs


def patch_embed_art(runtime, bg_z_path, blur_z_path, icon_z_path):
    """Patch runtime.c to inflate background, blur, and icon from NRO .rodata instead of SD."""
    r = replace_once
    embed_block = f'''extern int uncompress(unsigned char *dest, unsigned long *destLen, const unsigned char *source, unsigned long sourceLen);
static const char pes6_art_locked_marker[] __attribute__((used)) = "[PES6-ART-LOCKED-C49]";
extern const unsigned char pes6_art_bg_z[];
extern const unsigned char pes6_art_bg_z_end[];
extern const unsigned char pes6_art_blur_z[];
extern const unsigned char pes6_art_blur_z_end[];
extern const unsigned char pes6_art_icon_z[];
extern const unsigned char pes6_art_icon_z_end[];
__asm__(
    ".section .rodata\\n"
    ".balign 8\\n"
    "pes6_art_bg_z:\\n"
    ".incbin \\"{bg_z_path}\\"\\n"
    "pes6_art_bg_z_end:\\n"
    ".balign 8\\n"
    "pes6_art_blur_z:\\n"
    ".incbin \\"{blur_z_path}\\"\\n"
    "pes6_art_blur_z_end:\\n"
    ".balign 8\\n"
    "pes6_art_icon_z:\\n"
    ".incbin \\"{icon_z_path}\\"\\n"
    "pes6_art_icon_z_end:\\n"
    ".previous\\n"
);
static void *pes6_art_inflate(const unsigned char *src, const unsigned char *end, size_t expected) {{
    void *out = malloc(expected);
    unsigned long dest_len = (unsigned long)expected;
    if (!out) return NULL;
    if (uncompress((unsigned char *)out, &dest_len, src, (unsigned long)(end - src)) != 0 || dest_len != expected) {{
        free(out);
        return NULL;
    }}
    return out;
}}
static int fx_art_load(struct fx_art *a,const char *root) {{'''

    runtime = r(runtime, 'static int fx_art_load(struct fx_art *a,const char *root) {', embed_block)
    runtime = r(
        runtime,
        '    snprintf(p,sizeof(p),"%s/launcher/background.rgba",root);a->bg=fx_asset_read(p,FX_W*FX_H*4);',
        '    (void)pes6_art_locked_marker;a->bg=pes6_art_inflate(pes6_art_bg_z,pes6_art_bg_z_end,FX_W*FX_H*4);',
    )
    runtime = r(
        runtime,
        '    snprintf(p,sizeof(p),"%s/launcher/blur.rgba",root);a->blur=fx_asset_read(p,FX_W*FX_H*4);',
        '    a->blur=pes6_art_inflate(pes6_art_blur_z,pes6_art_blur_z_end,FX_W*FX_H*4);',
    )
    runtime = r(
        runtime,
        '    snprintf(p,sizeof(p),"%s/launcher/icon.rgba",root);a->icon=fx_asset_read(p,256*256*4);',
        '    a->icon=pes6_art_inflate(pes6_art_icon_z,pes6_art_icon_z_end,256*256*4);',
    )
    runtime = r(
        runtime,
        '#define FX_APP_VERSION "0.1.0-C48-JIT"',
        f'#define FX_APP_VERSION "{EMBED_ART_VERSION}"',
    )
    runtime = r(
        runtime,
        '#define FX_RELEASE "v0.1.0-C48-JIT"',
        f'#define FX_RELEASE "v{EMBED_ART_VERSION}"',
    )
    return runtime
