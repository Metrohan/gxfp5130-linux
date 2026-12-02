/*
 * FPrint Print handling - Private APIs
 * Copyright (C) 2007 Daniel Drake <dsd@gentoo.org>
 * Copyright (C) 2019 Benjamin Berg <bberg@redhat.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#include "fpi-print.h"
#include "sigfm/sigfm.hpp"
#define FP_COMPONENT "print"
#include "fpi-log.h"

#include "fp-print-private.h"
#include "fpi-device.h"
#include "fpi-compat.h"

/**
 * SECTION: fpi-print
 * @title: Internal FpPrint
 * @short_description: Internal fingerprint handling routines
 *
 * Interaction with prints and their storage. See also the public
 * #FpPrint routines.
 */

/**
 * fpi_print_add_print:
 * @print: A #FpPrint
 * @add: Print to append to @print
 *
 * Appends the single #FPI_PRINT_NBIS or #FPI_PRINT_SIGFM print from @add
 * to the collection of prints in @print. Both print objects need to be of
 * the same type for this to work.
 */
void
fpi_print_add_print (FpPrint *print, FpPrint *add)
{
  g_return_if_fail (print->type == FPI_PRINT_NBIS ||
                    print->type == FPI_PRINT_SIGFM);
  g_return_if_fail (add->type == FPI_PRINT_NBIS ||
                    add->type == FPI_PRINT_SIGFM);
  g_return_if_fail (add->type == print->type);
  g_return_if_fail (add->prints->len > 0);

  g_assert (add->prints->len == 1);
  void * to_add =
    print->type == FPI_PRINT_NBIS ?
    g_memdup2 (add->prints->pdata[0], sizeof (struct xyt_struct)) :
    (void *) sigfm_copy_info (add->prints->pdata[0]);
  /* Enrolled samples go before any added by template update. */
  g_ptr_array_insert (print->prints, print->prints->len - print->sigfm_adapted, to_add);
}

/**
 * fpi_print_set_type:
 * @print: A #FpPrint
 * @type: The newly type of the print data
 *
 * This function can only be called exactly once. Drivers should
 * call it after creating a new print, or to initialize the template
 * print passed during enrollment.
 */
void
fpi_print_set_type (FpPrint     *print,
                    FpiPrintType type)
{
  g_return_if_fail (FP_IS_PRINT (print));
  /* We only allow setting this once! */
  g_return_if_fail (print->type == FPI_PRINT_UNDEFINED);

  print->type = type;
  if (print->type == FPI_PRINT_NBIS || print->type == FPI_PRINT_SIGFM)
    {
      g_assert_null (print->prints);
      print->prints = g_ptr_array_new_with_free_func (
        print->type == FPI_PRINT_NBIS ? g_free :
        (void (*)(void *))(sigfm_free_info));
    }
  g_object_notify (G_OBJECT (print), "fpi-type");
}

/**
 * fpi_print_set_device_stored:
 * @print: A #FpPrint
 * @device_stored: Whether the print is stored on the device or not
 *
 * Drivers must set this to %TRUE for any print that is really a handle
 * for data that is stored on the device itself.
 */
void
fpi_print_set_device_stored (FpPrint *print,
                             gboolean device_stored)
{
  g_return_if_fail (FP_IS_PRINT (print));

  print->device_stored = device_stored;
  g_object_notify (G_OBJECT (print), "device-stored");
}

/* XXX: This is the old version, but wouldn't it be smarter to instead
 * use the highest quality mintutiae? Possibly just using bz_prune from
 * upstream? */
static void
minutiae_to_xyt (struct fp_minutiae *minutiae,
                 int                 bwidth,
                 int                 bheight,
                 struct xyt_struct  *xyt)
{
  int i;
  struct fp_minutia *minutia;
  struct minutiae_struct c[MAX_FILE_MINUTIAE];

  /* struct xyt_struct uses arrays of MAX_BOZORTH_MINUTIAE (200) */
  int nmin = min (minutiae->num, MAX_BOZORTH_MINUTIAE);

  for (i = 0; i < nmin; i++)
    {
      minutia = minutiae->list[i];

      lfs2nist_minutia_XYT (&c[i].col[0], &c[i].col[1], &c[i].col[2],
                            minutia, bwidth, bheight);
      c[i].col[3] = sround (minutia->reliability * 100.0);

      if (c[i].col[2] > 180)
        c[i].col[2] -= 360;
    }

  qsort ((void *) &c, (size_t) nmin, sizeof (struct minutiae_struct),
         sort_x_y);

  for (i = 0; i < nmin; i++)
    {
      xyt->xcol[i]     = c[i].col[0];
      xyt->ycol[i]     = c[i].col[1];
      xyt->thetacol[i] = c[i].col[2];
    }
  xyt->nrows = nmin;
}

/**
 * fpi_print_add_from_image:
 * @print: A #FpPrint
 * @image: A #FpImage
 * @error: Return location for error
 *
 * Extracts the minutiae from the given image and adds it to @print of
 * type #FPI_PRINT_NBIS or #FPI_PRINT_SIGFM.
 *
 * The @image will be kept so that API users can get retrieve it e.g.
 * for debugging purposes.
 *
 * Returns: %TRUE on success
 */
gboolean
fpi_print_add_from_image (FpPrint *print,
                          FpImage *image,
                          GError **error)
{
  GPtrArray *minutiae;
  struct fp_minutiae _minutiae;
  struct xyt_struct *xyt;

  if ((print->type != FPI_PRINT_NBIS && print->type != FPI_PRINT_SIGFM) ||
      !image)
    {
      g_set_error (error,
                   G_IO_ERROR,
                   G_IO_ERROR_INVALID_DATA,
                   "Cannot add print data from image!");
      return FALSE;
    }
  if (print->type == FPI_PRINT_NBIS)
    {
      minutiae = fp_image_get_minutiae (image);
      if (!minutiae || minutiae->len == 0)
        {
          g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                       "No minutiae found in image or not yet detected!");
          return FALSE;
        }

      _minutiae.num = minutiae->len;
      _minutiae.list = (struct fp_minutia **) minutiae->pdata;
      _minutiae.alloc = minutiae->len;

      xyt = g_new0 (struct xyt_struct, 1);
      minutiae_to_xyt (&_minutiae, image->width, image->height, xyt);
      g_ptr_array_add (print->prints, xyt);
    }
  else if (print->type == FPI_PRINT_SIGFM)
    {
      SigfmImgInfo * info = fp_image_get_sigfm_info (image);
      g_ptr_array_add (print->prints, info);
    }

  g_clear_object (&print->image);
  print->image = g_object_ref (image);
  g_object_notify (G_OBJECT (print), "image");

  return TRUE;
}

/**
 * fpi_print_bz3_match:
 * @template: A #FpPrint containing one or more prints
 * @print: A newly scanned #FpPrint to test
 * @bz3_threshold: The BZ3 match threshold
 * @error: Return location for error
 *
 * Match the newly scanned @print (containing exactly one print) against the
 * prints contained in @template which will have been stored during enrollment.
 *
 * Both @template and @print need to be of type #FPI_PRINT_NBIS for this to
 * work.
 *
 * Returns: Whether the prints match, @error will be set if #FPI_MATCH_ERROR is returned
 */
FpiMatchResult
fpi_print_bz3_match (FpPrint *template, FpPrint *print, gint bz3_threshold, GError **error)
{
  struct xyt_struct *pstruct;
  gint probe_len;
  gint i;

  /* XXX: Use a different error type? */
  if (template->type != FPI_PRINT_NBIS)
    {
      *error = fpi_device_error_new_msg (FP_DEVICE_ERROR_NOT_SUPPORTED,
                                         "It is only possible to match NBIS type print data");
      return FPI_MATCH_ERROR;
    }

  if (print->prints->len != 1)
    {
      *error = fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL,
                                         "New print contains more than one print!");
      return FPI_MATCH_ERROR;
    }

  pstruct = g_ptr_array_index (print->prints, 0);
  probe_len = bozorth_probe_init (pstruct);

  for (i = 0; i < template->prints->len; i++)
    {
      struct xyt_struct *gstruct;
      gint score;
      gstruct = g_ptr_array_index (template->prints, i);
      score = bozorth_to_gallery (probe_len, pstruct, gstruct);
      fp_dbg ("score %d/%d", score, bz3_threshold);

      if (score >= bz3_threshold)
        return FPI_MATCH_SUCCESS;
    }

  return FPI_MATCH_FAIL;
}

/**
 * fpi_print_sigfm_match:
 * @template: A #FpPrint containing one or more prints
 * @print: A newly scanned #FpPrint to test
 * @bz3_threshold: The BZ3 match threshold
 * @error: Return location for error
 *
 * Match the newly scanned @print (containing exactly one print) against the
 * prints contained in @template which will have been stored during enrollment.
 *
 * Both @template and @print need to be of type #FPI_PRINT_SIGFM for this to
 * work.
 *
 * Returns: Whether the prints match, @error will be set if #FPI_MATCH_ERROR is returned
 */
FpiMatchResult
fpi_print_sigfm_match (FpPrint * template, FpPrint * print,
                     gint bz3_threshold, GError ** error)
{
  if (template->type != FPI_PRINT_SIGFM)
    {
      *error = fpi_device_error_new_msg (
        FP_DEVICE_ERROR_NOT_SUPPORTED,
        "Cannot call sigfm match with non-sigfm print data, type was %d",
        template->type);
      return FPI_MATCH_ERROR;
    }
  SigfmImgInfo * against = g_ptr_array_index (print->prints, 0);
  for (int i = 0; i != template->prints->len; ++i)
    {
      SigfmImgInfo * pinfo = g_ptr_array_index (template->prints, i);
      int score = sigfm_match_score (pinfo, against);
      if (score < 0)
        {
          *error = fpi_device_error_new_msg (FP_DEVICE_ERROR_DATA_INVALID,
                                             "error in sigfm_match_score");
          return FPI_MATCH_ERROR;
        }
      fp_dbg ("sigfm score %d/%d", score, bz3_threshold);
      if (score >= bz3_threshold)
        return FPI_MATCH_SUCCESS;
    }
  return FPI_MATCH_FAIL;
}

/**
 * fpi_print_sigfm_adapt:
 * @template: A #FPI_PRINT_SIGFM #FpPrint that @print just matched
 * @print: The newly scanned #FpPrint (exactly one print)
 * @threshold: The match threshold
 * @min_support: How many enrolled samples must each match @print
 * @max_adapted: How many added samples are kept after the enrolled ones
 *
 * Template update: returns a copy of @template with @print added, so the
 * print follows slow changes in the finger's appearance. Once @max_adapted
 * samples were added, the oldest added one is dropped; enrolled samples are
 * never dropped. Only enrolled samples count as support, so a wrongly added
 * sample can never let further scans in on its own. @template is not changed.
 *
 * Returns: (transfer full) (nullable): The updated template, or %NULL if
 *   fewer than @min_support enrolled samples match @print
 */
FpPrint *
fpi_print_sigfm_adapt (FpPrint *template, FpPrint *print, gint threshold,
                       guint min_support, guint max_adapted)
{
  g_autoptr(GError) error = NULL;
  g_autofree guchar *data = NULL;
  SigfmImgInfo *probe;
  FpPrint *copy;
  guint enrolled, support = 0;
  gsize len;

  g_return_val_if_fail (max_adapted > 0, NULL);

  if (template->type != FPI_PRINT_SIGFM || print->type != FPI_PRINT_SIGFM ||
      print->prints->len != 1)
    return NULL;

  probe = g_ptr_array_index (print->prints, 0);
  enrolled = template->prints->len - template->sigfm_adapted;
  for (guint i = 0; i < enrolled; i++)
    if (sigfm_match_score (g_ptr_array_index (template->prints, i), probe) >= threshold)
      support++;

  if (support < min_support)
    {
      fp_dbg ("sigfm adapt: %u/%u enrolled samples match, need %u", support, enrolled, min_support);
      return NULL;
    }

  if (!fp_print_serialize (template, &data, &len, &error) ||
      !(copy = fp_print_deserialize (data, len, &error)))
    {
      g_warning ("sigfm adapt: could not copy template: %s", error->message);
      return NULL;
    }

  while (copy->sigfm_adapted >= max_adapted)
    {
      g_ptr_array_remove_index (copy->prints, enrolled);
      copy->sigfm_adapted--;
    }
  g_ptr_array_add (copy->prints, sigfm_copy_info (probe));
  copy->sigfm_adapted++;
  fp_dbg ("sigfm adapt: %u/%u enrolled samples match, %u added samples",
          support, enrolled, copy->sigfm_adapted);
  return copy;
}

static void
close_fd (int *fd)
{
  if (*fd >= 0)
    close (*fd);
}

#define AUTOFD __attribute__((cleanup (close_fd))) int

static gboolean
errno_error (GError **error, const gchar *what, const gchar *name)
{
  int err = errno;

  g_set_error (error, G_IO_ERROR, g_io_error_from_errno (err),
               "%s %s: %s", what, name, g_strerror (err));
  return FALSE;
}

/* Copy all extended attributes (SELinux label, POSIX ACLs, ...) of @from to
 * @to. A filesystem without xattr support has nothing to copy. An xattr that
 * changes between the size query and the read fails the copy (and the save). */
static gboolean
copy_xattrs (int from, int to, GError **error)
{
  g_autofree gchar *names = NULL;
  ssize_t size = flistxattr (from, NULL, 0);

  if (size == 0 || (size < 0 && errno == ENOTSUP))
    return TRUE;
  if (size > 0)
    {
      names = g_malloc (size);
      size = flistxattr (from, names, size);
    }
  if (size < 0)
    return errno_error (error, "listing xattrs of", "stored print");

  for (const gchar *n = names; n < names + size; n += strlen (n) + 1)
    {
      g_autofree guchar *value = NULL;
      g_autofree guchar *cur = NULL;
      ssize_t want = fgetxattr (from, n, NULL, 0);
      ssize_t vlen = -1;

      if (want >= 0)
        {
          value = g_malloc (want + 1);
          cur = g_malloc (want + 1);
          vlen = fgetxattr (from, n, value, want + 1);
        }
      if (vlen < 0)
        return errno_error (error, "reading xattr", n);

      /* The new file normally gets the same SELinux label from its
       * directory. Setting it anyway needs relabel permission, which
       * fprintd's policy does not grant, so skip values that already match. */
      if (fgetxattr (to, n, cur, want + 1) == vlen && memcmp (cur, value, vlen) == 0)
        continue;
      if (fsetxattr (to, n, value, vlen, 0) < 0)
        return errno_error (error, "copying xattr", n);
    }

  return TRUE;
}

/**
 * fpi_print_replace_stored:
 * @base_dir: Root of the print store, e.g. "/var/lib/fprint"
 * @parts: (array zero-terminated=1): Path components below @base_dir; the
 *   last one is the file name, the others are directories
 * @data: New file contents
 * @len: Length of @data
 * @error: Return location for an error
 *
 * Replaces an already stored print file, for a caller that may be running
 * as root in a directory other users can write to. Every component must be
 * a plain name (no "/", ".", ".." or empty), and symlinks are refused at
 * every level: the path is walked by descriptor with O_NOFOLLOW. The file
 * is never created; if it is missing, a %G_IO_ERROR_NOT_FOUND error is set.
 * The new contents go to a temporary file next to it, which gets the old
 * file's owner, mode and xattrs and then is renamed over it, so a failure
 * leaves the old file intact.
 *
 * Returns: %TRUE on success
 */
gboolean
fpi_print_replace_stored (const gchar        *base_dir,
                          const gchar *const *parts,
                          const guchar       *data,
                          gsize               len,
                          GError            **error)
{
  AUTOFD dir = -1;
  AUTOFD old = -1;
  AUTOFD tmp = -1;
  g_autofree gchar *tmp_name = NULL;
  struct stat st, tst;
  const gchar *name;
  guint n;

  g_return_val_if_fail (base_dir != NULL && parts != NULL && parts[0] != NULL, FALSE);

  for (n = 0; parts[n]; n++)
    if (!parts[n][0] || strchr (parts[n], '/') ||
        !g_strcmp0 (parts[n], ".") || !g_strcmp0 (parts[n], ".."))
      {
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_FILENAME,
                     "invalid path component \"%s\"", parts[n]);
        return FALSE;
      }
  name = parts[n - 1];

  dir = open (base_dir, O_PATH | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
  if (dir < 0)
    return errno_error (error, "opening", base_dir);

  for (guint i = 0; i + 1 < n; i++)
    {
      int next = openat (dir, parts[i], O_PATH | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

      if (next < 0)
        return errno_error (error, "opening", parts[i]);
      close (dir);
      dir = next;
    }

  /* O_NONBLOCK so that a FIFO planted here cannot hang us */
  old = openat (dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
  if (old < 0)
    return errno_error (error, "opening", name);
  if (fstat (old, &st) < 0)
    return errno_error (error, "stat", name);
  if (!S_ISREG (st.st_mode))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_REGULAR_FILE,
                   "%s is not a regular file", name);
      return FALSE;
    }

  for (int tries = 0; tmp < 0 && tries < 8; tries++)
    {
      g_free (tmp_name);
      tmp_name = g_strdup_printf (".%s.%08x", name, g_random_int ());
      tmp = openat (dir, tmp_name,
                    O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
      if (tmp < 0 && errno != EEXIST)
        return errno_error (error, "creating", tmp_name);
    }
  if (tmp < 0)
    return errno_error (error, "creating", tmp_name);

  for (gsize done = 0; done < len;)
    {
      ssize_t w = write (tmp, data + done, len - done);

      if (w < 0 && errno == EINTR)
        continue;
      if (w < 0)
        {
          errno_error (error, "writing", tmp_name);
          goto fail;
        }
      done += w;
    }

  if (fstat (tmp, &tst) < 0 ||
      ((tst.st_uid != st.st_uid || tst.st_gid != st.st_gid) &&
       fchown (tmp, st.st_uid, st.st_gid) < 0))
    {
      errno_error (error, "setting owner of", tmp_name);
      goto fail;
    }

  /* xattrs before the mode: setting an ACL rewrites the mode bits */
  if (!copy_xattrs (old, tmp, error))
    goto fail;

  if (fchmod (tmp, st.st_mode & 07777) < 0 || fsync (tmp) < 0 ||
      renameat (dir, tmp_name, dir, name) < 0)
    {
      errno_error (error, "replacing", name);
      goto fail;
    }

  return TRUE;

fail:
  unlinkat (dir, tmp_name, 0);
  return FALSE;
}

/**
 * fpi_print_generate_user_id:
 * @print: #FpPrint to generate the ID for
 *
 * Generates a string identifier for the represented print. This identifier
 * encodes some metadata about the print. It also includes a random string
 * and may be assumed to be unique.
 *
 * This is useful if devices are able to store a string identifier, but more
 * storing more metadata may be desirable. In effect, this means the driver
 * can provide somewhat more meaningful data to fp_device_list_prints().
 *
 * The generated ID may be truncated after 23 characters. However, more space
 * is required to include the username, and it is recommended to store at
 * at least 31 bytes.
 *
 * The generated format may change in the future. It is versioned though and
 * decoding should remain functional.
 *
 * Returns: A unique string of 23 + strlen(username) characters
 */
gchar *
fpi_print_generate_user_id (FpPrint *print)
{
  const gchar *username = NULL;
  gchar *user_id = NULL;
  const GDate *date;
  gint y = 0, m = 0, d = 0;
  gint32 rand_id = 0;

  g_assert (print);
  date = fp_print_get_enroll_date (print);
  if (date && g_date_valid (date))
    {
      y = g_date_get_year (date);
      m = g_date_get_month (date);
      d = g_date_get_day (date);
    }

  username = fp_print_get_username (print);
  if (!username)
    username = "nobody";

  if (g_strcmp0 (g_getenv ("FP_DEVICE_EMULATION"), "1") == 0)
    rand_id = 0;
  else
    rand_id = g_random_int ();

  user_id = g_strdup_printf ("FP1-%04d%02d%02d-%X-%08X-%s",
                             y, m, d,
                             fp_print_get_finger (print),
                             rand_id,
                             username);

  return user_id;

}

/**
 * fpi_print_fill_from_user_id:
 * @print: #FpPrint to fill metadata into
 * @user_id: An ID that was likely encoded using fpi_print_generate_user_id()
 *
 * This is the reverse operation of fpi_print_generate_user_id(), allowing
 * the driver to encode some print metadata in a string.
 *
 * Returns: Whether a valid ID was found
 */
gboolean
fpi_print_fill_from_user_id (FpPrint *print, const char *user_id)
{
  g_return_val_if_fail (user_id, FALSE);

  /* The format has 24 bytes at the start and some dashes in the right places */
  if (g_str_has_prefix (user_id, "FP1-") && strlen (user_id) >= 24 &&
      user_id[12] == '-' && user_id[14] == '-' && user_id[23] == '-')
    {
      g_autofree gchar *copy = g_strdup (user_id);
      g_autoptr(GDate) date = NULL;
      gint32 date_ymd;
      gint32 finger;
      gchar *username;
      /* Try to parse information from the string. */

      copy[12] = '\0';
      date_ymd = g_ascii_strtod (copy + 4, NULL);
      if (date_ymd > 0)
        date = g_date_new_dmy (date_ymd % 100,
                               (date_ymd / 100) % 100,
                               date_ymd / 10000);
      else
        date = g_date_new ();

      fp_print_set_enroll_date (print, date);

      copy[14] = '\0';
      finger = g_ascii_strtoll (copy + 13, NULL, 16);
      fp_print_set_finger (print, finger);

      /* We ignore the next chunk, it is just random data.
       * Then comes the username; nobody is the default if the metadata
       * is unknown */
      username = copy + 24;
      if (strlen (username) > 0 && g_strcmp0 (username, "nobody") != 0)
        fp_print_set_username (print, username);

      return TRUE;
    }

  return FALSE;
}
