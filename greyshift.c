/*
    This file is part of darktable,
    Copyright (C) 2026 darktable developers.

    darktable is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    darktable is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with darktable.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "bauhaus/bauhaus.h"
#include "common/imagebuf.h"
#include "develop/imageop.h"
#include "develop/imageop_gui.h"
#include "iop/iop_api.h"

#include <stdlib.h>

DT_MODULE_INTROSPECTION(1, dt_iop_greyshift_params_t)

typedef struct dt_iop_greyshift_params_t
{
  float scalar; // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.2 $DESCRIPTION: "strength"
  float low_range_min;  // $MIN: 0.0 $MAX: 0.5 $DEFAULT: 0.21 $DESCRIPTION: "shadows range min"
  float low_range_max;  // $MIN: 0.0 $MAX: 0.5 $DEFAULT: 0.29 $DESCRIPTION: "shadows range max"
  float mid_range_min;  // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.47 $DESCRIPTION: "midtones range min"
  float mid_range_max;  // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.54 $DESCRIPTION: "midtones range max"
  float high_range_min; // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.72 $DESCRIPTION: "highlights range min"
  float high_range_max; // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.80 $DESCRIPTION: "highlights range max"
  float r_weight; // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.5 $DESCRIPTION: "red weight"
  float g_weight; // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.5 $DESCRIPTION: "green weight"
  float b_weight; // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.5 $DESCRIPTION: "blue weight"
  float lum_weight; // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 0.0 $DESCRIPTION: "luminance weight"
  float use_gamma; // $MIN: 0.0 $MAX: 1.0 $DEFAULT: 1.0 $DESCRIPTION: "gamma sampling"
} dt_iop_greyshift_params_t;

typedef struct dt_iop_greyshift_gui_data_t
{
  GtkWidget *scalar;
  GtkWidget *low_range_min, *low_range_max;
  GtkWidget *mid_range_min, *mid_range_max;
  GtkWidget *high_range_min, *high_range_max;
  GtkWidget *r_weight, *g_weight, *b_weight, *lum_weight;
} dt_iop_greyshift_gui_data_t;

const char *name()
{
  return _("greyShift");
}

const char **description(dt_iop_module_t *self)
{
  return dt_iop_set_description(self,
    _("neutralizes color cast by sampling tonal ranges in R, G, B, and luminance"),
    _("corrective or creative"),
    _("linear, RGB, scene-referred"),
    _("linear, RGB"),
    _("linear, RGB, scene-referred"));
}

int flags()
{
  return IOP_FLAGS_INCLUDE_IN_STYLES | IOP_FLAGS_SUPPORTS_BLENDING;
}

int default_group()
{
  return IOP_GROUP_COLOR | IOP_GROUP_GRADING;
}

dt_iop_colorspace_type_t default_colorspace(dt_iop_module_t *self,
                                           dt_dev_pixelpipe_t *pipe,
                                           dt_dev_pixelpipe_iop_t *piece)
{
  return IOP_CS_RGB;
}

void commit_params(dt_iop_module_t *self,
                   dt_iop_params_t *p1,
                   dt_dev_pixelpipe_t *pipe,
                   dt_dev_pixelpipe_iop_t *piece)
{
  memcpy(piece->data, p1, self->params_size);
}

static inline float perceptual_luminance(float r, float g, float b)
{
  return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

static inline float linear_to_gamma(float linear)
{
  return (linear <= 0.0031308f) ? linear * 12.92f : 1.055f * powf(linear, 1.0f/2.4f) - 0.055f;
}

static inline float gamma_corrected_luminance(float r, float g, float b)
{
  return linear_to_gamma(perceptual_luminance(r, g, b));
}

void process(dt_iop_module_t *self,
             dt_dev_pixelpipe_iop_t *piece,
             const void *const ivoid,
             void *const ovoid,
             const dt_iop_roi_t *const roi_in,
             const dt_iop_roi_t *const roi_out)
{
  const dt_iop_greyshift_params_t *d = piece->data;
  const int ch = piece->colors;

  if(!dt_iop_have_required_input_format(ch, self, piece->colors,
                                        ivoid, ovoid, roi_in, roi_out))
    return;

  const int width = roi_out->width;
  const int height = roi_out->height;

  if(d->scalar <= 0.0f)
  {
    dt_iop_copy_image_roi(ovoid, ivoid, ch, roi_in, roi_out);
    return;
  }

  typedef struct
  {
    float sum_r, sum_g, sum_b;
    int count;
  } tonal_rgb_t;

  typedef struct
  {
    float sum_lum;
    int count;
  } tonal_lum_t;

  tonal_rgb_t low_rgb = { 0.0f, 0.0f, 0.0f, 0 };
  tonal_rgb_t mid_rgb = { 0.0f, 0.0f, 0.0f, 0 };
  tonal_rgb_t high_rgb = { 0.0f, 0.0f, 0.0f, 0 };

  tonal_lum_t low_lum = { 0.0f, 0 };
  tonal_lum_t mid_lum = { 0.0f, 0 };
  tonal_lum_t high_lum = { 0.0f, 0 };

  const float low_min = d->low_range_min;
  const float low_max = d->low_range_max;
  const float mid_min = d->mid_range_min;
  const float mid_max = d->mid_range_max;
  const float high_min = d->high_range_min;
  const float high_max = d->high_range_max;

  const float r_w = d->r_weight;
  const float g_w = d->g_weight;
  const float b_w = d->b_weight;
  const float lum_w = d->lum_weight;
  const int use_gamma = (d->use_gamma > 0.5f);

  const float *const in = (const float *)ivoid;

  for(int j = 0; j < height; j++)
  {
    for(int i = 0; i < width; i++)
    {
      const size_t idx = (size_t)ch * (j * width + i);
      const float r_lin = in[idx];
      const float g_lin = in[idx + 1];
      const float b_lin = in[idx + 2];

      float r, g, b, lum;
      if(use_gamma)
      {
        r = linear_to_gamma(r_lin);
        g = linear_to_gamma(g_lin);
        b = linear_to_gamma(b_lin);
        lum = perceptual_luminance(r, g, b);
      }
      else
      {
        r = r_lin;
        g = g_lin;
        b = b_lin;
        lum = perceptual_luminance(r, g, b);
      }

      if(lum >= low_min && lum <= low_max)
      {
        low_rgb.sum_r += r;
        low_rgb.sum_g += g;
        low_rgb.sum_b += b;
        low_rgb.count++;
        low_lum.sum_lum += lum;
        low_lum.count++;
      }
      else if(lum >= mid_min && lum <= mid_max)
      {
        mid_rgb.sum_r += r;
        mid_rgb.sum_g += g;
        mid_rgb.sum_b += b;
        mid_rgb.count++;
        mid_lum.sum_lum += lum;
        mid_lum.count++;
      }
      else if(lum >= high_min && lum <= high_max)
      {
        high_rgb.sum_r += r;
        high_rgb.sum_g += g;
        high_rgb.sum_b += b;
        high_rgb.count++;
        high_lum.sum_lum += lum;
        high_lum.count++;
      }
    }
  }

  float low_offset_r = 0.0f, low_offset_g = 0.0f, low_offset_b = 0.0f;
  float mid_offset_r = 0.0f, mid_offset_g = 0.0f, mid_offset_b = 0.0f;
  float high_offset_r = 0.0f, high_offset_g = 0.0f, high_offset_b = 0.0f;

  float low_offset_lum = 0.0f, mid_offset_lum = 0.0f, high_offset_lum = 0.0f;

  if(low_rgb.count > 0)
  {
    const float low_avg = (low_rgb.sum_r + low_rgb.sum_g + low_rgb.sum_b) / (3.0f * low_rgb.count);
    low_offset_r = low_rgb.sum_r / low_rgb.count - low_avg;
    low_offset_g = low_rgb.sum_g / low_rgb.count - low_avg;
    low_offset_b = low_rgb.sum_b / low_rgb.count - low_avg;

    const float neutral_lum = perceptual_luminance(low_avg, low_avg, low_avg);
    low_offset_lum = low_lum.sum_lum / low_lum.count - neutral_lum;
  }

  if(mid_rgb.count > 0)
  {
    const float mid_avg = (mid_rgb.sum_r + mid_rgb.sum_g + mid_rgb.sum_b) / (3.0f * mid_rgb.count);
    mid_offset_r = mid_rgb.sum_r / mid_rgb.count - mid_avg;
    mid_offset_g = mid_rgb.sum_g / mid_rgb.count - mid_avg;
    mid_offset_b = mid_rgb.sum_b / mid_rgb.count - mid_avg;

    const float neutral_lum = perceptual_luminance(mid_avg, mid_avg, mid_avg);
    mid_offset_lum = mid_lum.sum_lum / mid_lum.count - neutral_lum;
  }

  if(high_rgb.count > 0)
  {
    const float high_avg = (high_rgb.sum_r + high_rgb.sum_g + high_rgb.sum_b) / (3.0f * high_rgb.count);
    high_offset_r = high_rgb.sum_r / high_rgb.count - high_avg;
    high_offset_g = high_rgb.sum_g / high_rgb.count - high_avg;
    high_offset_b = high_rgb.sum_b / high_rgb.count - high_avg;

    const float neutral_lum = perceptual_luminance(high_avg, high_avg, high_avg);
    high_offset_lum = high_lum.sum_lum / high_lum.count - neutral_lum;
  }

  const float avg_offset_r = (low_offset_r + mid_offset_r + high_offset_r) / 3.0f;
  const float avg_offset_g = (low_offset_g + mid_offset_g + high_offset_g) / 3.0f;
  const float avg_offset_b = (low_offset_b + mid_offset_b + high_offset_b) / 3.0f;
  const float avg_offset_lum = (low_offset_lum + mid_offset_lum + high_offset_lum) / 3.0f;

  const float strength = d->scalar;
  const float total_weight = r_w + g_w + b_w + lum_w;
  const float inv_weight = (total_weight > 0.0f) ? (1.0f / total_weight) : 1.0f;

  const float final_offset_r = (r_w * avg_offset_r + lum_w * avg_offset_lum) * inv_weight;
  const float final_offset_g = (g_w * avg_offset_g + lum_w * avg_offset_lum) * inv_weight;
  const float final_offset_b = (b_w * avg_offset_b + lum_w * avg_offset_lum) * inv_weight;

  float *const out = (float *)ovoid;

  for(int j = 0; j < height; j++)
  {
    for(int i = 0; i < width; i++)
    {
      const size_t idx = (size_t)ch * (j * width + i);

      out[idx]     = in[idx]     - final_offset_r * strength;
      out[idx + 1] = in[idx + 1] - final_offset_g * strength;
      out[idx + 2] = in[idx + 2] - final_offset_b * strength;
      out[idx + 3] = in[idx + 3];
    }
  }
}

void gui_init(dt_iop_module_t *self)
{
  dt_iop_greyshift_gui_data_t *g = IOP_GUI_ALLOC(greyshift);
  self->widget = dt_gui_vbox();

  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(_("correction strength")), FALSE, FALSE, 5);
  g->scalar = dt_bauhaus_slider_from_params(self, "scalar");

  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(NULL), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(_("shadows range")), FALSE, FALSE, 5);
  g->low_range_min = dt_bauhaus_slider_from_params(self, "low_range_min");
  g->low_range_max = dt_bauhaus_slider_from_params(self, "low_range_max");

  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(NULL), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(_("midtones range")), FALSE, FALSE, 5);
  g->mid_range_min = dt_bauhaus_slider_from_params(self, "mid_range_min");
  g->mid_range_max = dt_bauhaus_slider_from_params(self, "mid_range_max");

  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(NULL), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(_("highlights range")), FALSE, FALSE, 5);
  g->high_range_min = dt_bauhaus_slider_from_params(self, "high_range_min");
  g->high_range_max = dt_bauhaus_slider_from_params(self, "high_range_max");

  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(NULL), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(_("channel weights")), FALSE, FALSE, 5);
  g->r_weight = dt_bauhaus_slider_from_params(self, "r_weight");
  g->g_weight = dt_bauhaus_slider_from_params(self, "g_weight");
  g->b_weight = dt_bauhaus_slider_from_params(self, "b_weight");
  g->lum_weight = dt_bauhaus_slider_from_params(self, "lum_weight");

  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(NULL), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(self->widget), gtk_label_new(_("gamma sampling (1=gamma, 0=linear)")), FALSE, FALSE, 5);
  GtkWidget *gamma_slider = dt_bauhaus_slider_from_params(self, "use_gamma");
  gtk_widget_set_tooltip_text(gamma_slider, _("use gamma-corrected sampling (matches Processing version)"));
}

void gui_update(dt_iop_module_t *self)
{
}

void gui_cleanup(dt_iop_module_t *self)
{
  dt_iop_greyshift_gui_data_t *g = self->gui_data;
  self->gui_data = NULL;
  if(g)
    dt_free_align(g);
}

// clang-format off
// modelines: These editor modelines have been set for all relevant files by tools/update_modelines.py
// vim: shiftwidth=2 expandtab tabstop=2 cindent
// kate: tab-indents: off; indent-width 2; replace-tabs on; indent-mode cstyle; remove-trailing-spaces modified;
// clang-format on

