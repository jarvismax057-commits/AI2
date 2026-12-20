#pragma once

#include "personal_ai/conversation.h"

#include <memory>
#include <string>

namespace personal_ai {

std::unique_ptr<TextModel> create_text_model();
std::string inference_backend_name();

}
