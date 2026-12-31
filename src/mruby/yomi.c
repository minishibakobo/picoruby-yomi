#include "mruby.h"
#include "mruby/presym.h"
#include "mruby/array.h"
#include "mruby/class.h"
#include "mruby/data.h"
#include "mruby/string.h"

static const struct mrb_data_type mrb_yomi_type = { "Yomi", mrb_free };

/* Yomi.new */
static mrb_value
mrb_yomi_initialize(mrb_state *mrb, mrb_value self)
{
  mrb_free(mrb, DATA_PTR(self));
  mrb_data_init(self, NULL, &mrb_yomi_type);
  yomi_reader *yomi = (yomi_reader *)mrb_malloc(mrb, sizeof(yomi_reader));
  mrb_data_init(self, yomi, &mrb_yomi_type);
  if (yomi_open(&yomi->dic, yomi_data, sizeof yomi_data)) {
    mrb_raise(mrb, E_RUNTIME_ERROR, YOMI_BROKEN);
  }
  return self;
}

/* read(text) -> String */
static mrb_value
mrb_yomi_read(mrb_state *mrb, mrb_value self)
{
  const char *text, *kana;
  mrb_get_args(mrb, "z", &text);
  yomi_reader *yomi = (yomi_reader *)mrb_data_get_ptr(mrb, self, &mrb_yomi_type);
  mrb_value all = mrb_str_new(mrb, NULL, 0);
  while ((kana = yomi_next(&yomi->dic, yomi->work, &text))) {
    mrb_str_cat_cstr(mrb, all, kana);
  }
  return all;
}

/* sentences(text) -> Array[String] */
static mrb_value
mrb_yomi_sentences(mrb_state *mrb, mrb_value self)
{
  const char *text, *kana;
  mrb_get_args(mrb, "z", &text);
  yomi_reader *yomi = (yomi_reader *)mrb_data_get_ptr(mrb, self, &mrb_yomi_type);
  mrb_value list = mrb_ary_new(mrb);
  int ai = mrb_gc_arena_save(mrb);
  while ((kana = yomi_next(&yomi->dic, yomi->work, &text))) {
    mrb_ary_push(mrb, list, mrb_str_new_cstr(mrb, kana));
    mrb_gc_arena_restore(mrb, ai);
  }
  return list;
}

void
mrb_picoruby_yomi_gem_init(mrb_state *mrb)
{
  struct RClass *class_Yomi = mrb_define_class_id(mrb, MRB_SYM(Yomi), mrb->object_class);
  MRB_SET_INSTANCE_TT(class_Yomi, MRB_TT_CDATA);

  mrb_define_method_id(mrb, class_Yomi, MRB_SYM(initialize), mrb_yomi_initialize, MRB_ARGS_NONE());
  mrb_define_method_id(mrb, class_Yomi, MRB_SYM(read), mrb_yomi_read, MRB_ARGS_REQ(1));
  mrb_define_method_id(mrb, class_Yomi, MRB_SYM(sentences), mrb_yomi_sentences, MRB_ARGS_REQ(1));
}

void
mrb_picoruby_yomi_gem_final(mrb_state *mrb)
{
}
