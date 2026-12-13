#pragma once
// Minimal ArduinoJson stand-in for HOST tests only (firmware uses the real
// library). Implements just the surface used by storage_parse.cpp:
// JsonDocument, deserializeJson(doc, text, len), doc[key] | default,
// doc[i][key], doc.size(), doc.is<JsonArray/JsonObject>(), assignment.
// The parser is strict about trailing garbage / malformed input, which is
// what the host parsing tests rely on (broken JSON -> error).

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

struct JsonArray
{
};
struct JsonObject
{
};

class DeserializationError
{
  bool error_;
public:
  DeserializationError(bool error = false) : error_(error) {}
  operator bool() const { return error_; }
  const char *c_str() const { return error_ ? "InvalidInput" : "Ok"; }
};

struct JsonValue
{
  enum Type
  {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object
  } type = Null;
  double num = 0;
  bool boolean = false;
  std::string str;
  std::vector<JsonValue> arr;
  std::vector<std::pair<std::string, JsonValue>> obj;

  JsonValue *find(const char *key)
  {
    if (type != Object)
      return nullptr;
    for (auto &kv : obj)
      if (kv.first == key)
        return &kv.second;
    return nullptr;
  }
  const JsonValue *find(const char *key) const
  {
    if (type != Object)
      return nullptr;
    for (const auto &kv : obj)
      if (kv.first == key)
        return &kv.second;
    return nullptr;
  }
  JsonValue *findOrCreate(const char *key)
  {
    if (type != Object)
    {
      type = Object;
      obj.clear();
    }
    if (JsonValue *v = find(key))
      return v;
    obj.push_back({key, JsonValue()});
    return &obj.back().second;
  }
};

class JsonVariantRef
{
  JsonValue *v_;
public:
  JsonVariantRef(JsonValue *v = nullptr) : v_(v) {}

  template <typename T>
  T operator|(T fallback) const
  {
    if (v_ == nullptr || v_->type != JsonValue::Number)
      return fallback;
    return static_cast<T>(v_->num);
  }

  JsonVariantRef &operator=(int x) { return assignNumber((double)x); }
  JsonVariantRef &operator=(long x) { return assignNumber((double)x); }
  JsonVariantRef &operator=(float x) { return assignNumber((double)x); }
  JsonVariantRef &operator=(double x) { return assignNumber(x); }

  JsonVariantRef operator[](const char *key) const
  {
    return JsonVariantRef(v_ ? const_cast<JsonValue *>(v_->find(key)) : nullptr);
  }
  JsonVariantRef operator[](size_t i) const
  {
    if (v_ == nullptr || v_->type != JsonValue::Array || i >= v_->arr.size())
      return JsonVariantRef(nullptr);
    return JsonVariantRef(&v_->arr[i]);
  }
  // Non-const building access (lastStateToDocument on host).
  JsonVariantRef child(const char *key) { return JsonVariantRef(v_->findOrCreate(key)); }

  size_t size() const
  {
    if (v_ == nullptr)
      return 0;
    if (v_->type == JsonValue::Array)
      return v_->arr.size();
    if (v_->type == JsonValue::Object)
      return v_->obj.size();
    return 0;
  }

  template <typename T>
  bool is() const;

private:
  JsonVariantRef &assignNumber(double x)
  {
    if (v_ == nullptr)
      return *this;
    v_->type = JsonValue::Number;
    v_->num = x;
    return *this;
  }
};

template <>
inline bool JsonVariantRef::is<JsonArray>() const
{
  return v_ != nullptr && v_->type == JsonValue::Array;
}
template <>
inline bool JsonVariantRef::is<JsonObject>() const
{
  return v_ != nullptr && v_->type == JsonValue::Object;
}

class JsonDocument
{
  JsonValue root_;
public:
  void clear() { root_ = JsonValue(); }

  JsonVariantRef operator[](const char *key) { return JsonVariantRef(root_.findOrCreate(key)); }
  JsonVariantRef operator[](const char *key) const
  {
    return JsonVariantRef(const_cast<JsonValue *>(root_.find(key)));
  }
  JsonVariantRef operator[](size_t i)
  {
    if (root_.type == JsonValue::Null)
      root_.type = JsonValue::Array;
    if (root_.type != JsonValue::Array)
      return JsonVariantRef(nullptr);
    if (i >= root_.arr.size())
      root_.arr.resize(i + 1);
    return JsonVariantRef(&root_.arr[i]);
  }
  JsonVariantRef operator[](size_t i) const
  {
    if (root_.type != JsonValue::Array || i >= root_.arr.size())
      return JsonVariantRef(nullptr);
    return JsonVariantRef(const_cast<JsonValue *>(&root_.arr[i]));
  }

  size_t size() const
  {
    if (root_.type == JsonValue::Array)
      return root_.arr.size();
    if (root_.type == JsonValue::Object)
      return root_.obj.size();
    return 0;
  }

  template <typename T>
  bool is() const
  {
    if (root_.type == JsonValue::Array)
      return JsonVariantRef(const_cast<JsonValue *>(&root_)).template is<T>();
    return JsonVariantRef(const_cast<JsonValue *>(&root_)).template is<T>();
  }

  friend DeserializationError deserializeJson(JsonDocument &doc, const char *data, size_t len);
};

namespace
{
struct Parser
{
  const char *p;
  const char *end;
  bool ok = true;

  void ws()
  {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
      p++;
  }
  bool eat(char c)
  {
    ws();
    if (p < end && *p == c)
    {
      p++;
      return true;
    }
    ok = false;
    return false;
  }
  bool parseString(std::string &out)
  {
    ws();
    if (p >= end || *p != '"')
    {
      ok = false;
      return false;
    }
    p++;
    out.clear();
    while (p < end && *p != '"')
    {
      if (*p == '\\')
      {
        p++;
        if (p >= end)
        {
          ok = false;
          return false;
        }
        switch (*p)
        {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        default: out += *p; break;
        }
        p++;
      }
      else
      {
        out += *p++;
      }
    }
    if (p >= end)
    {
      ok = false;
      return false;
    }
    p++; // closing quote
    return true;
  }
  JsonValue value()
  {
    JsonValue v;
    ws();
    if (p >= end)
    {
      ok = false;
      return v;
    }
    if (*p == '{')
    {
      p++;
      v.type = JsonValue::Object;
      ws();
      if (p < end && *p == '}')
      {
        p++;
        return v;
      }
      while (true)
      {
        std::string key;
        if (!parseString(key) || !eat(':'))
          return v;
        JsonValue val = value();
        if (!ok)
          return v;
        v.obj.push_back({key, val});
        ws();
        if (p < end && *p == ',')
        {
          p++;
          continue;
        }
        if (p < end && *p == '}')
        {
          p++;
          return v;
        }
        ok = false;
        return v;
      }
    }
    if (*p == '[')
    {
      p++;
      v.type = JsonValue::Array;
      ws();
      if (p < end && *p == ']')
      {
        p++;
        return v;
      }
      while (true)
      {
        JsonValue el = value();
        if (!ok)
          return v;
        v.arr.push_back(el);
        ws();
        if (p < end && *p == ',')
        {
          p++;
          continue;
        }
        if (p < end && *p == ']')
        {
          p++;
          return v;
        }
        ok = false;
        return v;
      }
    }
    if (*p == '"')
    {
      v.type = JsonValue::String;
      parseString(v.str);
      return v;
    }
    if (std::strncmp(p, "true", 4) == 0 && (size_t)(end - p) >= 4)
    {
      p += 4;
      v.type = JsonValue::Bool;
      v.boolean = true;
      return v;
    }
    if (std::strncmp(p, "false", 5) == 0 && (size_t)(end - p) >= 5)
    {
      p += 5;
      v.type = JsonValue::Bool;
      return v;
    }
    if (std::strncmp(p, "null", 4) == 0 && (size_t)(end - p) >= 4)
    {
      p += 4;
      return v;
    }
    char *e = nullptr;
    double d = std::strtod(p, &e);
    if (e == p)
    {
      ok = false;
      return v;
    }
    p = e;
    v.type = JsonValue::Number;
    v.num = d;
    return v;
  }
};
} // namespace

inline DeserializationError deserializeJson(JsonDocument &doc, const char *data, size_t len)
{
  if (data == nullptr)
    return DeserializationError(true);
  Parser ps{data, data + len, true};
  JsonValue v = ps.value();
  ps.ws();
  if (!ps.ok || ps.p != ps.end)
    return DeserializationError(true);
  doc.root_ = v;
  return DeserializationError(false);
}
