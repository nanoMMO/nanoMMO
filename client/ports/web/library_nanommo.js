// JavaScript side of client/platform/text_field.h, page_keys.h and voice.h.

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
          const x = touch.clientX - rect.left;
          const y = touch.clientY - rect.top;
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
      bar.ariaLabel = field.hint;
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

  $nanommoPage__postset: 'nanommoPage.start();',
  $nanommoPage: {
    touched: false,

    start: () => {
      // GLFW hears a release on the canvas alone, and a drag can end outside
      // the window.
      const canvas = Module['canvas'];
      canvas.addEventListener('pointerdown', (event) => {
        nanommoPage.touched = event.pointerType === 'touch';
        if (event.pointerType === 'mouse') {
          canvas.setPointerCapture(event.pointerId);
        }
      });
      // A move to a screen of another density resizes the canvas, after GLFW has
      // set one pixel per point.
      const watchDensity = () => {
        matchMedia(`(resolution: ${devicePixelRatio}dppx)`).addEventListener(
          'change',
          () => {
            setTimeout(() => window.dispatchEvent(new Event('resize')));
            watchDensity();
          },
          { once: true },
        );
      };
      watchDensity();
      // Browsers hold the sound back until the player does something, and
      // miniaudio waits for a click.
      const wake = () => {
        const audio = window.miniaudio;
        if (audio && navigator.userActivation?.hasBeenActive !== false) {
          window.removeEventListener('keydown', wake, true);
          audio.unlock();
        }
      };
      window.addEventListener('keydown', wake, true);
    },
  },

  // Replaces GLFW's handlers of keydown, keyup, keypress and blur.
  $nanommoKeys__deps: ['$GLFW', '$nanommoPage'],
  $nanommoKeys__postset: 'nanommoKeys.start();',
  $nanommoKeys: {
    writing: false,
    pasted: null,
    // DOM key codes sent to GLFW, by event.code.
    down: new Map(),
    // By event.code, those no frame has seen yet, and those to release after
    // one has.
    pressed: new Set(),
    released: new Set(),
    // An <input> at the cursor of the text field, where an input method, a dead
    // key or a character panel can write, and what it wrote.
    composer: null,
    wanted: false,
    composing: false,
    composed: '',

    start: () => {
      nanommoKeys.addComposer();
      const keyPress = GLFW.onKeyPress;
      GLFW.onKeydown = nanommoKeys.press;
      GLFW.onKeyup = nanommoKeys.release;
      const canvas = Module['canvas'];
      // On the window, it hears the elements as well. raylib hears the canvas,
      // whose place the composer has while the player writes.
      GLFW.onBlur = (event) => {
        if (event.target === window) {
          [...nanommoKeys.down.keys()].forEach(nanommoKeys.lift);
          if (document.activeElement === nanommoKeys.composer) {
            canvas.dispatchEvent(new FocusEvent('blur'));
          }
        } else if (event.target === canvas && event.relatedTarget === nanommoKeys.composer) {
          event.stopImmediatePropagation();
        }
      };
      window.addEventListener('focus', () => {
        if (document.activeElement === nanommoKeys.composer) {
          canvas.dispatchEvent(new FocusEvent('focus'));
        }
      });
      GLFW.onKeyPress = (event) => {
        if (nanommoKeys.elsewhere(event)) {
          return;
        }
        keyPress(event);
        // Firefox searches the page on / and '.
        event.preventDefault();
      };
      window.addEventListener('paste', (event) => {
        if (nanommoKeys.writing && !nanommoKeys.elsewhere(event)) {
          nanommoKeys.pasted = event.clipboardData.getData('text/plain');
          event.preventDefault();
        }
      });
      // Safari sends paste to a page without an input after this alone.
      window.addEventListener('beforepaste', (event) => {
        if (nanommoKeys.writing && !nanommoKeys.elsewhere(event)) {
          event.preventDefault();
        }
      });
    },

    addComposer: () => {
      const composer = document.createElement('input');
      composer.id = 'composer';
      composer.type = 'text';
      composer.tabIndex = -1;
      composer.autocomplete = 'off';
      composer.spellcheck = false;
      composer.setAttribute('aria-label', 'Text of the game');
      composer.style.cssText =
        'position:fixed;left:0;top:0;width:1em;padding:0;border:0;outline:0;opacity:0;' +
        'pointer-events:none;background:#1e0e11;color:#f3e9dc;text-decoration:underline;' +
        'font-family:system-ui,sans-serif';
      const take = () => {
        nanommoKeys.composed += composer.value;
        composer.value = '';
      };
      composer.addEventListener('compositionstart', () => {
        nanommoKeys.composing = true;
        composer.style.opacity = 1;
      });
      composer.addEventListener('compositionend', () => {
        nanommoKeys.composing = false;
        composer.style.opacity = 0;
        take();
      });
      composer.addEventListener('input', () => {
        composer.style.width = `${composer.value.length + 1}em`;
        if (!nanommoKeys.composing) {
          take();
        }
      });
      document.body.append(composer);
      nanommoKeys.composer = composer;
    },

    // The text bar of a touch screen edits its text.
    elsewhere: (event) =>
      event.target instanceof HTMLInputElement && event.target !== nanommoKeys.composer,

    // The place of a key for the game, as GLFW has it on a computer, and its
    // letter for the shortcuts of a text field.
    keyCode: (event) => {
      if (event.key === 'Meta') {
        return 0x5b;
      }
      const place = /^(?:Key|Digit)(.)$/.exec(event.code);
      return place && !nanommoKeys.writing ? place[1].charCodeAt(0) : event.keyCode;
    },

    press: (event) => {
      // 229 is a key that an input method took.
      if (nanommoKeys.elsewhere(event) || event.isComposing || event.keyCode === 229) {
        return;
      }
      const { writing, down, pressed, released } = nanommoKeys;
      const shortcut = event.ctrlKey || event.metaKey;
      const code = event.code || event.key;
      const letter = String.fromCharCode(event.keyCode);
      if (event.key !== 'Meta' && event.metaKey && !writing) {
        return;
      }
      // Its text comes with the paste event.
      if (writing && ((shortcut && letter === 'V') || (event.shiftKey && event.key === 'Insert'))) {
        return;
      }
      // Cmd+Left leaves the page, and Cmd+A selects it.
      if (
        event.key === 'Backspace' ||
        event.key === 'Tab' ||
        (writing && shortcut && ('AYZ'.includes(letter) || event.key.startsWith('Arrow')))
      ) {
        event.preventDefault();
      }
      if (!down.has(code)) {
        down.set(code, nanommoKeys.keyCode(event));
        pressed.add(code);
      }
      released.delete(code);
      // macOS sends no keyup for a key pressed with Cmd.
      if (event.metaKey && event.key !== 'Meta') {
        released.add(code);
      }
      GLFW.onKeyChanged(down.get(code), 1);
    },

    release: (event) => {
      nanommoKeys.letGo(event.code || event.key);
      if (event.key === 'Meta') {
        [...nanommoKeys.down.keys()]
          .filter((code) => !/^(Shift|Control|Alt|Meta)/.test(code))
          .forEach(nanommoKeys.letGo);
      }
    },

    // A press and a release between two frames would go unseen.
    letGo: (code) => {
      if (nanommoKeys.pressed.has(code)) {
        nanommoKeys.released.add(code);
      } else {
        nanommoKeys.lift(code);
      }
    },

    lift: (code) => {
      const { down, pressed, released } = nanommoKeys;
      const keyCode = down.get(code);
      pressed.delete(code);
      released.delete(code);
      if (down.delete(code)) {
        GLFW.onKeyChanged(keyCode, 0);
      }
    },
  },

  nanommo_apple_keyboard: () => /Mac|iPhone|iPad/.test(navigator.platform),

  nanommo_keys_frame__deps: ['$nanommoKeys'],
  nanommo_keys_frame: (writing) => {
    const { pressed, released } = nanommoKeys;
    nanommoKeys.writing = writing !== 0;
    [...released].filter((code) => !pressed.has(code)).forEach(nanommoKeys.lift);
    pressed.clear();
    // Each frame, since a click takes the focus back to the canvas.
    const { composer, wanted } = nanommoKeys;
    const has = document.activeElement === composer;
    // On a touch screen the text bar has this work, with a keyboard.
    if (wanted && !has && !nanommoPage.touched && document.hasFocus()) {
      composer.focus({ preventScroll: true });
    } else if (!wanted && has) {
      Module['canvas'].focus({ preventScroll: true });
    }
  },

  nanommo_compose_at__deps: ['$nanommoKeys'],
  nanommo_compose_at: (wanted, x, y, height) => {
    nanommoKeys.wanted = wanted !== 0;
    if (wanted) {
      const { style } = nanommoKeys.composer;
      style.left = `${x}px`;
      style.top = `${y}px`;
      style.height = style.lineHeight = `${height}px`;
      style.fontSize = `${0.82 * height}px`;
    }
  },

  nanommo_take_composed__deps: ['$nanommoKeys', '$stringToNewUTF8'],
  nanommo_take_composed: () => {
    const text = nanommoKeys.composed;
    nanommoKeys.composed = '';
    return text ? stringToNewUTF8(text) : 0;
  },

  nanommo_take_pasted__deps: ['$nanommoKeys', '$stringToNewUTF8'],
  nanommo_take_pasted: () => {
    const text = nanommoKeys.pasted;
    nanommoKeys.pasted = null;
    return text ? stringToNewUTF8(text) : 0;
  },

  nanommo_copy__deps: ['$UTF8ToString'],
  nanommo_copy: (pointer) => {
    const text = UTF8ToString(pointer);
    // For http:// pages and frames without the permission.
    const byCommand = () => {
      const fill = (event) => {
        event.clipboardData.setData('text/plain', text);
        event.preventDefault();
      };
      document.addEventListener('copy', fill, true);
      document.execCommand('copy');
      document.removeEventListener('copy', fill, true);
    };
    if (navigator.clipboard) {
      navigator.clipboard.writeText(text).catch(byCommand);
    } else {
      byCommand();
    }
  },

  // #news and #focus are live regions, which a screen reader reads as their
  // text changes.
  nanommo_voice_speak: (text, language, speed, aloud, urgent) => {
    const words = UTF8ToString(text);
    const lang = UTF8ToString(language);
    const region = document.getElementById(urgent ? 'focus' : 'news');
    const line = document.createElement('p');
    line.lang = lang;
    line.textContent = words;
    if (urgent) {
      region.replaceChildren(line);
    } else {
      region.append(line);
      setTimeout(() => line.remove(), 10000);
    }
    if (aloud && window.speechSynthesis) {
      const spoken = new SpeechSynthesisUtterance(words);
      spoken.lang = lang;
      spoken.rate = speed;
      window.speechSynthesis.speak(spoken);
    }
  },

  nanommo_voice_speaking: () => {
    const voice = window.speechSynthesis;
    return voice && (voice.speaking || voice.pending) ? 1 : 0;
  },

  nanommo_voice_hush: () => window.speechSynthesis?.cancel(),
});
