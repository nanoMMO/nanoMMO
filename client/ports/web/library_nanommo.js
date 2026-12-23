// JavaScript side of client/platform/text_field.h.

addToLibrary({
  $nanommoText: {
    fields: [],
    next: [],
    // Id of the edited field, its new text, and the id of
    // the field ended by Enter.
    editing: 0,
    changed: null,
    entered: 0,
    bar: null,

    start: () => {
      if (nanommoText.bar) {
        return;
      }
      const bar = document.getElementById('text-bar');
      const canvas = Module['canvas'];
      nanommoText.bar = bar;
      canvas.addEventListener(
        'touchend',
        (event) => {
          const touch = event.changedTouches[0];
          const rect = canvas.getBoundingClientRect();
          const x = (touch.clientX - rect.left) * (canvas.width / rect.width);
          const y = (touch.clientY - rect.top) * (canvas.height / rect.height);
          const field = nanommoText.fields.find(
            (f) => x >= f.x && x < f.x + f.width && y >= f.y && y < f.y + f.height,
          );
          if (field) {
            nanommoText.open(field);
          } else if (nanommoText.editing) {
            nanommoText.close();
          }
        },
        true,
      );
      bar.addEventListener('input', () => {
        nanommoText.changed = { id: nanommoText.editing, text: bar.value };
      });
      bar.addEventListener('keydown', (event) => {
        if (event.key === 'Enter') {
          event.preventDefault();
          nanommoText.changed = { id: nanommoText.editing, text: bar.value };
          nanommoText.entered = nanommoText.editing;
          nanommoText.close();
        }
      });
      // The keyboard was dismissed or the focus moved elsewhere.
      bar.addEventListener('blur', () => {
        if (nanommoText.editing) {
          nanommoText.close();
        }
      });
    },

    open: (field) => {
      const bar = nanommoText.bar;
      bar.type = field.password ? 'password' : 'text';
      bar.placeholder = field.hint;
      bar.value = field.text;
      bar.hidden = false;
      nanommoText.editing = field.id;
      bar.focus();
      bar.setSelectionRange(bar.value.length, bar.value.length);
    },

    close: () => {
      nanommoText.editing = 0;
      nanommoText.bar.hidden = true;
      nanommoText.bar.blur();
    },
  },

  nanommo_text_fields_begin__deps: ['$nanommoText'],
  nanommo_text_fields_begin: () => {
    nanommoText.start();
    nanommoText.next = [];
  },

  nanommo_text_field__deps: ['$nanommoText', '$UTF8ToString'],
  nanommo_text_field: (id, x, y, width, height, password, hint, text) => {
    nanommoText.next.push({
      id,
      x,
      y,
      width,
      height,
      password: password !== 0,
      hint: UTF8ToString(hint),
      text: UTF8ToString(text),
    });
  },

  // Closes the editor if its field is no longer drawn.
  nanommo_text_fields_end__deps: ['$nanommoText'],
  nanommo_text_fields_end: () => {
    nanommoText.fields = nanommoText.next;
    const editing = nanommoText.editing;
    if (editing && !nanommoText.fields.some((f) => f.id === editing)) {
      nanommoText.close();
    }
  },

  nanommo_text_editing__deps: ['$nanommoText'],
  nanommo_text_editing: () => nanommoText.editing,

  nanommo_text_take__deps: ['$nanommoText', '$stringToUTF8'],
  nanommo_text_take: (text, size) => {
    const changed = nanommoText.changed;
    if (!changed) {
      return 0;
    }
    nanommoText.changed = null;
    stringToUTF8(changed.text, text, size);
    return changed.id;
  },

  nanommo_text_take_enter__deps: ['$nanommoText'],
  nanommo_text_take_enter: () => {
    const entered = nanommoText.entered;
    nanommoText.entered = 0;
    return entered;
  },
});
