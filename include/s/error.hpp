#pragma once

#include "s/token.hpp"
#include <stdexcept>
#include <string>
#include <vector>

namespace s {

class Error : public std::runtime_error {
public:
  Error(SourcePos pos, std::string message, std::string hint = {},
        std::string code = "SE000", std::string subject = {}, std::string suggestion = {})
      : std::runtime_error(std::move(message)), pos_(pos), hint_(std::move(hint)),
        code_(std::move(code)), subject_(std::move(subject)), suggestion_(std::move(suggestion)) {}
  SourcePos pos() const { return pos_; }
  const std::string& hint() const { return hint_; }
  const std::string& code() const { return code_; }
  const std::string& subject() const { return subject_; }
  const std::string& suggestion() const { return suggestion_; }
private:
  SourcePos pos_;
  std::string hint_, code_, subject_, suggestion_;
};

// Scope-aware, conservative spelling suggestions (including transpositions).
std::vector<std::string> similar_names(const std::string& name, const std::vector<std::string>& candidates);
Error unknown_name(SourcePos pos, const std::string& name, const std::vector<std::string>& candidates);
Error unknown_member(SourcePos pos, const std::string& owner, const std::string& name,
                     const std::vector<std::string>& candidates, bool method=false);
std::string format_error(const Error& error, const std::string& source);
std::string format_error(const Error& error, const std::string& source, bool color);

} // namespace s
