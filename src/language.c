#include "language.h"

const Language language_text = {"text", 0, {0}, 4, 0, ""};
const Language language_c = {"c", "//", {0}, 2, 2, "{(["};
const Language language_cpp = {"cpp", "//", {"///", "//!"}, 2, 2, "{(["};
const Language language_python = {"python", "#", {0}, 4, 4, "{([:"};
