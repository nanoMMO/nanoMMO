#ifndef NANOMMO_CLIENT_UI_PAGE_LETTERS_H_
#define NANOMMO_CLIENT_UI_PAGE_LETTERS_H_

namespace nanommo {

/// Whether the browser may draw a letter that the game's fonts lack. False for
/// control characters, the private use area, which has the icons, and the
/// replacement character.
bool LetterOfThePage(int letter);

/// Adds the fonts of the browser to the font added last, for letters that the
/// sources lack, such as Chinese and Japanese ones. A letter is drawn into the
/// atlas when it is first shown. No-op outside a browser.
///
/// ```
///   ImFont::Sources  Commissioner --> Alegreya Sans --> browser --> icons
/// ```
void AddPageLetters(float size, int weight);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PAGE_LETTERS_H_
