#ifndef MAIN_H
#define MAIN_H

int		first = 1; /* TRUE if this is first image or after fullscreen or iconifying */
char		infotext[BUF_LEN];
GMainLoop	*qiv_main_loop;
gint            num_monitors;
#if GDK_MAJOR_VERSION < 3
GdkScreen       *qiv_screen;
#endif
GdkDisplay      *qiv_display;
GdkRectangle    *monitor;

#if GDK_MAJOR_VERSION < 3
GdkColor    image_bg;
GdkColormap *cmap; /* global colormap */
#else
GdkRGBA     image_bg;
#endif
char    *image_bg_spec = IMAGE_BG;
int     images; /* Number of images in current collection */
char    **image_names = NULL; /* Filenames of the images */
int     image_idx = 0; /* Index of current image displayed. 0 = 1st image */
int     max_image_cnt = 0; /* # images currently allocated into arrays */
time_t  current_mtime; /* modification time of file currently loaded */
qiv_deletedfile *deleted_files;
int     delete_idx;
char    select_dir[FILENAME_LEN];
char    *comment=NULL;
char    *artist=NULL;
gint    jpeg_prog=0;
off_t   file_size;

/* stuff for rendering statusbar, infotext, etc ... */
PangoLayout     *layout;
PangoFontMetrics *metrics;
PangoFontDescription *fontdesc;
PangoLayout     *layoutComment;
PangoFontMetrics *metricsComment;
PangoFontDescription *fontdescComment;
PangoLayout     *layoutArtist;
PangoFontMetrics *metricsArtist;
PangoFontDescription *fontdescArtist;

/* Options and such */

int	filter = FILTER;
gint	center = CENTER;
gint	cycle = 0; /* TRUE if cycle between images */
gint	default_brightness = DEFAULT_BRIGHTNESS;
gint	default_contrast = DEFAULT_CONTRAST;
gint	default_gamma = DEFAULT_GAMMA;
gint	delay = SLIDE_DELAY; /* delay in slideshow mode in seconds */
int	readonly = 0; /* TRUE if (un)deletion of images should be impossible */
int	random_order; /* TRUE if random delay in slideshow */
int	random_replace = 1; /* random with replacement by default */
int	fullscreen; /* TRUE if fullscreen mode */
int	maxpect; /* TRUE if autozoom (fit-to-screen) mode */
int	statusbar_fullscreen = 1; /* TRUE if statusbar in fullscreen is turned on (default) */
int	statusbar_window = 0; /* FALSE if statusbar in window is turned off (default) */
int	comment_window = 0; /* FALSE if comment in window is turned off (default) */
int	artist_window = 0; /* FALSE if artist info in window is turned off (default) */
int	slide; /* 1=slide show running */
int	scale_down; /* resize down if image x/y > screen */
int	recursive; /* descend recursively */
int	followlinks; /* follow symlinks to dirs */
int	to_root; /* display on root (centered) */
int	to_root_t; /* display on root (tiled) */
int	to_root_s; /* display on root (stretched) */
int	transparency; /* transparency on/off */
int	do_grab; /* grab keboard/pointer (default off) */
int	disable_grab; /* disable keyboard/mouse grabbing in fullscreen mode */
int	max_rand_num; /* the largest random number range we will ask for */
int	fixed_window_size = 0; /* window with fixed size (default off) */
int	fixed_zoom_factor = 0; /* fixed zoom factor (percentage) (default off) */
int zoom_factor = 0; /* zoom factor */
float highDPIfactor = 1.0; /* resize all images by this factor to compensate for high (or low) DPI screens */
int watch_file = 0; /* watch current files Timestamp, reload if changed */
int magnify = 0; /* [lc] */
int user_screen = 0; /* preferred (by user) monitor */
int browse = 0; /* scan directory of file for browsing */
int autorotate = 1; /* autorotate JPEGs according to EXIF tag */
int rotation = 0; /* rotation x degrees clockwise, 1=90degrees 2=180degrees 3=270degrees */
int vikeys = 0; /* option to give us some vi-like keys (for movement) */
int trashbin = 0; /* option to use users trash bin instead of local .qiv_trash when deleting image */
char *artist_ignore = ""; /* option to NOT show artist info if it is equal to this string */

#ifdef SUPPORT_LCMS
const char* source_profile = NULL;
const char* display_profile = NULL;
cmsHPROFILE h_source_profile;
cmsHPROFILE h_display_profile;
cmsHTRANSFORM h_cms_transform_rgb;
cmsHTRANSFORM h_cms_transform_rgba;
int cms_transform = 0;
#endif


/* Used for the ? key */

const char *helpstrs[] =
{
    VERSION_FULL,
    "",
    "space/left mouse/wheel right      next picture",
    "backspace/right mouse/wheel left  previous picture",
    "PgDn/wheel down                   5 pictures forward",
    "PgUp/wheel up                     5 pictures backward",
    "q/ESC/middle mouse                exit",
    "",
    "0-9                  Run 'qiv-command <key> <current-img>'",
    "^<string><return>    Run 'qiv-command ^<string> <current-img>'",
    "?/F1                 show keys (in fullscreen mode)",
    "F11/F12              in/decrease slideshow delay (1 second)",
    "a                    copy current image to .qiv-select",
    "A                    artist (author) info on/off",
    "d/D/del              move picture to .qiv-trash (to trash bin with --trashbin option)",
    "u                    undelete the previously trashed image",
    "+/=/mouse btn 9      zoom in (10% / +50% if above 100%)",
    "-/mouse btn 8        zoom out (10%)",
    "e                    center mode on/off",
    "f                    fullscreen mode on/off",
    "m                    scale to screen size on/off",
    "t                    scale down on/off",
    "X                    cycle through monitors",
    "s                    slide show on/off",
    "p                    transparency on/off",
    "r                    random order on/off",
    "b                    - brightness",
    "B                    + brightness",
    "c                    - contrast",
    "C                    + contrast",
    "g                    - gamma",
    "G                    + gamma",
    "o                    reset brightness, contrast, gamma",
    "h                    flip horizontal",
    "v                    flip vertical",
    "k                    rotate right",
    "l                    rotate left",
    "jtx<return>          jump to image number x",
    "jfx<return>          jump forward x images",
    "jbx<return>          jump backward x images",
    "enter/return         reset zoom, rotation and color settings",
#ifdef HAVE_EXIF
    "E                    display Exif information",
#endif
    "i                    statusbar on/off",
    "J                    JPEG comments on/off",
    "I                    iconify window",
    "w                    watch file on/off",
    "x                    center image on background",
    "y                    tile image on background",
    "z                    stretch image on background",
    ",                    grab on/off",
    "<                    turn on/off magnifying window",
    "arrow keys/wheel           move image (in fullscreen mode)",
    "arrow keys/wheel+Shift     move image faster (in fullscreen mode)",
    "NumPad-arrow keys+NumLock  move image faster (in fullscreen mode)",
    NULL
};

/* For --help output, we'll skip the first two lines. */

const char **helpkeys = helpstrs+2;

/* Used for filtering */

const char *image_extensions[] = {
#ifdef EXTN_JPEG
    ".jpg",".jpeg", ".jpe",
#endif
#ifdef EXTN_GIF
    ".gif",
#endif
#ifdef EXTN_TIFF
    ".tif",".tiff",
#endif
#ifdef EXTN_XPM
    ".xpm",
#endif
#ifdef EXTN_PNG
    ".png",".pjpeg",
#endif
#ifdef EXTN_PPM
    ".ppm",
#endif
#ifdef EXTN_PNM
    ".pnm",
#endif
#ifdef EXTN_PGM
    ".pgm",  ".pbm",
#endif
#ifdef EXTN_PCX
    ".pcx",
#endif
#ifdef EXTN_BMP
    ".bmp",
#endif
#ifdef EXTN_EIM
    ".eim",
#endif
#ifdef EXTN_TGA
    ".tga",
#endif
#ifdef EXTN_ICO
    ".ico",
#endif
#ifdef EXTN_ICNS
    ".icns",
#endif
#ifdef EXTN_WMF
    ".wmf",
#endif
#ifdef EXTN_SVG
    ".svg", ".svgz",
#endif
#ifdef EXTN_WEBP
    ".webp",
#endif
#ifdef EXTN_HEIF
    ".heic", ".heif", ".avif",
#endif
    NULL
};

#ifdef HAVE_MAGIC
const char *image_magic[] = {
#ifdef EXTN_JPEG
  "JPEG image data",
#endif
#ifdef EXTN_GIF
  "GIF image data",
#endif
#ifdef EXTN_TIFF
  "TIFF image data",
#endif
#ifdef EXTN_XPM
  "X pixmap image",
#endif
#ifdef EXTN_PNG
  "PNG image data",
#endif
#ifdef EXTN_PGM
  "Netpbm PBM",
  "Netpbm PPM",
#endif
#ifdef EXTN_BMP
  "PC bitmap",
#endif
#ifdef EXTN_TGA
  "Targa image data",
#endif
#ifdef EXTN_PCX
  "PCX ver. 3.0 image",
#endif
#ifdef EXTN_SVG
  "SVG Scalable Vector",
#endif
#ifdef EXTN_ICO
  "MS Windows icon resource",
#endif
#ifdef EXTN_ICNS
  "Mac OS X icon",
#endif
#ifdef EXTN_WEBP
  "RIFF (little-endian) data, Web/P image",
#endif
#ifdef EXTN_HEIF
  "ISO Media, HEIF Image",
  "ISO Media, AVIF Image",
#endif
 NULL
};
#endif


#endif /* MAIN_H */
