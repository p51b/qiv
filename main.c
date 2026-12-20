/*
  Module       : main.c
  Purpose      : GDK Quick Image Viewer (qiv)
  More         : see qiv README
  Homepage     : http://qiv.spiegl.de/
  Original     : http://www.klografx.net/qiv/
  Policy       : GNU GPL
*/

#define _DEFAULT_SOURCE
#include <gdk/gdkx.h>
#include <stdio.h>
#include <signal.h>
#include <sys/time.h>
#include <ctype.h>
#include <string.h>

#ifdef HAVE_MAGIC
#include <magic.h>
#endif

#include "qiv.h"
#include "main.h"

qiv_image main_img;
qiv_mgl   magnify_img; /* [lc] */

static int check_extension(const char *);
static void qiv_signal_usr(int sig);
static gboolean qiv_handle_timer(gpointer);
static void qiv_timer_restart(gpointer);

#ifdef HAVE_MAGIC
static int check_magic(magic_t cookie, const char *name);
#endif

#ifdef SUPPORT_LCMS
/* Read the ICC profile from the X root window property _ICC_PROFILE
 * (ICC Profiles in X Specification 0.2).  Returns NULL when unavailable. */
static cmsHPROFILE qiv_get_x11_display_profile(void)
{
    Display *dpy = gdk_x11_get_default_xdisplay();
    if (dpy == NULL)
        return NULL;

    Window root = DefaultRootWindow(dpy);
    Atom atom = XInternAtom(dpy, "_ICC_PROFILE", True);
    if (atom == None)
        return NULL;

    Atom actual_type = None;
    int actual_format = 0;
    unsigned long nitems = 0, bytes_after = 0;
    unsigned char *prop = NULL;
    if (XGetWindowProperty(dpy, root, atom, 0, 0x1fffffffL, False, AnyPropertyType,
                           &actual_type, &actual_format, &nitems, &bytes_after,
                           &prop) != Success)
        return NULL;

    cmsHPROFILE profile = NULL;
    if (prop != NULL && actual_format == 8 && nitems > 0)
        profile = cmsOpenProfileFromMem(prop, (cmsUInt32Number)nitems);
    if (prop != NULL)
        XFree(prop);
    return profile;
}
#endif

int main(int argc, char **argv)
{
  struct timeval tv;
  int i;

  // [as] workaround for problem with X composite extension
  // is this still needed with imlib2 ??
  putenv("XLIB_SKIP_ARGB_VISUALS=1");
#if GDK_MAJOR_VERSION > 2
  // set GDK backend to x11. Otherwise qiv won't work on wayland.
  gdk_set_allowed_backends("x11");
#endif
  /* Randomize seed for 'true' random */
  gettimeofday(&tv,NULL);
  srand(tv.tv_usec*1000000+tv.tv_sec);

  /* Initialize GDK */
  int has_display = gdk_init_check(&argc,&argv);

  /* Set up our options, image list, etc */
  strncpy(select_dir, SELECT_DIR, sizeof select_dir);
  reset_mod(&main_img);

  // need to be initialized to NULL
  main_img.win = NULL;
  main_img.pb = NULL;
  magnify_img.win = NULL;

  options_read(argc, argv, &main_img);

  if (!images) { /* No images to display */
    g_print("qiv: cannot load any images.\n");
    usage(argv[0],1);
  }
  if (!has_display) { /* No DISPLAY */
    g_print("qiv: DISPLAY not set.\n");
    usage(argv[0],1);
  }
#ifdef SUPPORT_LCMS
  /* read profiles if provided */
  if (cms_transform)
  {
    if (source_profile) {
      h_source_profile = cmsOpenProfileFromFile(source_profile, "r");
    } else {
      h_source_profile = cmsCreate_sRGBProfile();
    }

    if (h_source_profile == NULL)
    {
      g_print("qiv: cannot create source color profile.\n");
      usage(argv[0],1);
    }

    if (display_profile) {
      if (strcmp(display_profile, "auto") == 0) {
        h_display_profile = qiv_get_x11_display_profile();
        if (h_display_profile == NULL) {
          g_print("qiv: -Z auto: _ICC_PROFILE is not set on the X root window; disabling colour management.\n");
        }
      } else {
        h_display_profile = cmsOpenProfileFromFile(display_profile, "r");
      }
    } else {
      h_display_profile = cmsCreate_sRGBProfile();
    }
    if (h_display_profile == NULL)
    {
      if (display_profile && strcmp(display_profile, "auto") == 0)
      {
        cms_transform = 0;
      }
      else
      {
        g_print("qiv: cannot create display color profile.\n");
        usage(argv[0],1);
      }
    }

    if (cms_transform)
    {
      /* GdkPixbuf stores RGB as 3 bytes per pixel and RGBA as 4 bytes per pixel
         (R,G,B,A in memory, no endian swap).  Build a transform for each layout
         instead of assuming a single BGRA buffer. */
      h_cms_transform_rgb = cmsCreateTransform(h_source_profile,
                                               TYPE_RGB_8,
                                               h_display_profile,
                                               TYPE_RGB_8,
                                               INTENT_PERCEPTUAL, 0);
      h_cms_transform_rgba = cmsCreateTransform(h_source_profile,
                                                TYPE_RGBA_8,
                                                h_display_profile,
                                                TYPE_RGBA_8,
                                                INTENT_PERCEPTUAL, 0);
    }
  }
#endif

  /* Load things from GDK */

  qiv_main_loop = g_main_loop_new(NULL, TRUE);

  qiv_display = gdk_display_get_default();
#if GDK_MAJOR_VERSION < 3
  qiv_screen  = gdk_screen_get_default();
  num_monitors = gdk_screen_get_n_monitors(qiv_screen);
#else
  num_monitors = gdk_display_get_n_monitors(qiv_display);
#endif
  monitor = malloc( num_monitors * sizeof(GdkRectangle));
  for(i=0; i< num_monitors ; i++)
  {
#if GDK_MAJOR_VERSION < 3
      gdk_screen_get_monitor_geometry(qiv_screen, i, &monitor[i]);
#else
      gdk_monitor_get_geometry(gdk_display_get_monitor(qiv_display, i), &monitor[i]);
#endif
  }

  if(user_screen < num_monitors)
  {
    main_img.mon_id = user_screen;
  }

  /* statusbar with pango */
  layout = pango_layout_new(gdk_pango_context_get());
  fontdesc = pango_font_description_from_string (STATUSBAR_FONT);

  /* set default fontsize if no fontsize is given */
  if(!pango_font_description_get_size(fontdesc))
  {
    pango_font_description_set_size(fontdesc, PANGO_SCALE * STATUSBAR_FS);
  }
  pango_font_description_set_size(fontdesc, pango_font_description_get_size(fontdesc) * highDPIfactor);

  metrics = pango_context_get_metrics (gdk_pango_context_get(), fontdesc, NULL);
  pango_layout_set_font_description (layout, fontdesc);

  /* jpeg comment with pango */
  layoutComment = pango_layout_new(gdk_pango_context_get());
  fontdescComment = pango_font_description_from_string (COMMENT_FONT);

  /* set default fontsize if no fontsize is given */
  if(!pango_font_description_get_size(fontdescComment))
  {
    pango_font_description_set_size(fontdescComment, PANGO_SCALE * COMMENT_FS);
  }
  pango_font_description_set_size(fontdescComment, pango_font_description_get_size(fontdescComment) * highDPIfactor);

  metricsComment = pango_context_get_metrics (gdk_pango_context_get(), fontdescComment, NULL);
  pango_layout_set_font_description (layoutComment, fontdescComment);

  /* show artist name with pango */
  layoutArtist = pango_layout_new(gdk_pango_context_get());
  fontdescArtist = pango_font_description_from_string (ARTIST_FONT);

  /* set default fontsize if no fontsize is given */
  if(!pango_font_description_get_size(fontdescArtist))
  {
    pango_font_description_set_size(fontdescArtist, PANGO_SCALE * ARTIST_FS);
  }
  pango_font_description_set_size(fontdescArtist, pango_font_description_get_size(fontdescArtist) * highDPIfactor);

  metricsArtist = pango_context_get_metrics (gdk_pango_context_get(), fontdescArtist, NULL);
  pango_layout_set_font_description (layoutArtist, fontdescArtist);

  max_rand_num = images;

  /* get colors */
#if GDK_MAJOR_VERSION < 3
  cmap = gdk_colormap_get_system();
  color_alloc(image_bg_spec, &image_bg);
#else
  gdk_rgba_parse(&image_bg, image_bg_spec);
#endif

  /* Display first image first, except in random mode */

  if (random_order)
    next_image(0);

  //disabled because 'params' is never used, see above
  //if (to_root || to_root_t || to_root_s) {
  //  params.flags |= PARAMS_VISUALID;
  //  (GdkVisual*)params.visualid = gdk_window_get_visual(GDK_ROOT_PARENT());
  //}

  /* Setup callbacks */

  gdk_event_handler_set(qiv_handle_event, &main_img, NULL);
  qiv_timer_restart(NULL);

  /* And signal catchers */

  signal(SIGTERM, finish);
  signal(SIGINT, finish);
  signal(SIGUSR1, qiv_signal_usr);
  signal(SIGUSR2, qiv_signal_usr);

  /* check for DPMS capability and disable it if slideshow
     was started from command options */
  dpms_check();
  if(slide){
    dpms_disable();
  }


  /* Load & display the first image */

  qiv_load_image(&main_img);

  if(watch_file){
    g_timeout_add_full(G_PRIORITY_DEFAULT_IDLE, 100, qiv_watch_file, &main_img, NULL);
  }

  g_main_loop_run(qiv_main_loop); /* will never return */
  return 0;
}


void qiv_exit(int code)
{
  G_UNREF_AND_NULL(main_img.pb);
  G_UNREF_AND_NULL(main_img.win);
  dpms_enable();

  pango_font_description_free (fontdesc);
  g_object_unref (layout);
  pango_font_metrics_unref(metrics);

  g_main_loop_unref(qiv_main_loop);
  finish(SIGTERM);        /* deprecated, subject to change */
}


/*
 * function for handling signals (only USR1 and USR2 handled)
 */

static void qiv_signal_usr(int sig)
{
  if (sig == SIGUSR1) {
    next_image(1);
  } else {
    next_image(-1);
  }
  qiv_load_image(&main_img);
}


/*
 * Slideshow timer function
 *
 * If this function returns false, the timer is destroyed
 * and qiv_timer_restart() is automatically called, which
 * then starts the timer again. Thus images which takes some
 * time to load will still be displayed for "delay" seconds.
 */

static gboolean qiv_handle_timer(gpointer data)
{
  if (*(int *)data || slide) {
    next_image(0);
    /* disable screensaver during slideshow */
    XResetScreenSaver(gdk_x11_display_get_xdisplay(qiv_display));
    qiv_load_image(&main_img);
  }
  return FALSE;
}


/*
 *    Slideshow timer (re)start function
 */

static void qiv_timer_restart(gpointer dummy)
{
  g_timeout_add_full(G_PRIORITY_DEFAULT_IDLE, delay,
                     qiv_handle_timer, &slide,
                     qiv_timer_restart);
}

/* Filter images by extension */

void filter_images(int *images, char **image_names)
{
  int i = 0;
#ifdef HAVE_MAGIC
  magic_t cookie;

  cookie = magic_open(MAGIC_SYMLINK);
  magic_load(cookie,NULL);
#endif

  while(i < *images) {
    if (check_extension(image_names[i])
#ifdef HAVE_MAGIC
            || check_magic(cookie, image_names[i])
#endif
       ) {
      i++;
    } else {
      int j = i;
      if (j < *images-1)
          image_idx--;
      while(j < *images-1) {
        image_names[j] = image_names[j+1];
        ++j;
      }
      --(*images);
    }
  }
#ifdef HAVE_MAGIC
  magic_close(cookie);
#endif
  if (image_idx < 0)
    image_idx = 0;
}

static int check_extension(const char *name)
{
  const char *extn = strrchr(name, '.');
  int i;

  if (extn)
    for (i=0; image_extensions[i]; i++)
      if (strcasecmp(extn, image_extensions[i]) == 0)
        return 1;

  return 0;
}

#ifdef HAVE_MAGIC
static int check_magic(magic_t cookie, const char *name)
{
  const char *description=NULL;
  int i;
  int ret=0;

  description = magic_file(cookie, name);
  if(description)
  {
    for(i=0; image_magic[i]; i++ )
      if (strncasecmp(description, image_magic[i], strlen(image_magic[i])) == 0)
      {
        ret = 1;
        break;
      }
  }
  return ret;
}
#endif
