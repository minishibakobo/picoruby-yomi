#include "mrubyc.h"

/* Yomi.new */
static void
c_yomi_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_value self = mrbc_instance_new(vm, v->cls, sizeof(yomi_reader));
  yomi_reader *yomi = (yomi_reader *)self.instance->data;
  if (yomi_open(&yomi->dic, yomi_data, sizeof yomi_data)) {
    mrbc_decref(&self);
    mrbc_raise(vm, MRBC_CLASS(RuntimeError), YOMI_BROKEN);
    return;
  }
  SET_RETURN(self);
}

static const char *
c_yomi_text(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (argc != 1 || v[1].tt != MRBC_TT_STRING) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "text must be a String");
    return NULL;
  }
  return (const char *)GET_STRING_ARG(1);
}

/* read(text) -> String */
static void
c_yomi_read(mrbc_vm *vm, mrbc_value v[], int argc)
{
  const char *kana, *text = c_yomi_text(vm, v, argc);
  if (!text) return;
  yomi_reader *yomi = (yomi_reader *)v->instance->data;
  mrbc_value all = mrbc_string_new(vm, NULL, 0);
  while ((kana = yomi_next(&yomi->dic, yomi->work, &text))) {
    mrbc_string_append_cstr(&all, kana);
  }
  SET_RETURN(all);
}

/* sentences(text) -> Array[String] */
static void
c_yomi_sentences(mrbc_vm *vm, mrbc_value v[], int argc)
{
  const char *kana, *text = c_yomi_text(vm, v, argc);
  if (!text) return;
  yomi_reader *yomi = (yomi_reader *)v->instance->data;
  mrbc_value list = mrbc_array_new(vm, 4);
  while ((kana = yomi_next(&yomi->dic, yomi->work, &text))) {
    mrbc_value one = mrbc_string_new_cstr(vm, kana);
    mrbc_array_push(&list, &one);
  }
  SET_RETURN(list);
}

void
mrbc_yomi_init(mrbc_vm *vm)
{
  mrbc_class *class_Yomi = mrbc_define_class(vm, "Yomi", mrbc_class_object);

  mrbc_define_method(vm, class_Yomi, "new", c_yomi_new);
  mrbc_define_method(vm, class_Yomi, "read", c_yomi_read);
  mrbc_define_method(vm, class_Yomi, "sentences", c_yomi_sentences);
}
