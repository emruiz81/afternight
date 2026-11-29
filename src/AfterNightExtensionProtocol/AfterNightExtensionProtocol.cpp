// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "AfterNightExtensionProtocol.h"

#include <QCborArray>
#include <QCborParserError>
#include <QCborValue>
#include <QChar>
#include <QString>
#include <QtEndian>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#define FMT_HEADER_ONLY
#include <fmt/format.h>

namespace
{

using an::ui::extensions::ExtensionProtocolError;
using an::ui::extensions::ExtensionProtocolErrorDomain;
using an::ui::extensions::ExtensionProtocolMessage;
using an::ui::extensions::RuntimeHelloAckMessage;
using an::ui::extensions::RuntimeHelloMessage;
using an::ui::extensions::SharedBufferAccessMode;
using an::ui::extensions::SharedBufferColorSpace;
using an::ui::extensions::SharedBufferDescriptor;
using an::ui::extensions::SharedBufferPixelFormat;
using an::ui::extensions::SharedBufferPixelType;
using an::ui::extensions::SharedBufferRole;

template <typename EnumT> struct EnumNameEntry
{
    EnumT value;
    std::string_view name;
};

template <typename EnumT, std::size_t N>
std::string_view enumName(const EnumT value, const std::array<EnumNameEntry<EnumT>, N>& entries)
{
    for (const auto& entry : entries)
    {
        if (entry.value == value)
        {
            return entry.name;
        }
    }

    return {};
}

template <typename EnumT, std::size_t N>
bool parseEnum(const std::string_view name, const std::array<EnumNameEntry<EnumT>, N>& entries, EnumT* out_value)
{
    for (const auto& entry : entries)
    {
        if (entry.name == name)
        {
            if (out_value)
            {
                *out_value = entry.value;
            }
            return true;
        }
    }

    return false;
}

const std::array<EnumNameEntry<ExtensionProtocolErrorDomain>, 6> kErrorDomains = {{
    {ExtensionProtocolErrorDomain::Runtime, "runtime"},
    {ExtensionProtocolErrorDomain::Logging, "logging"},
    {ExtensionProtocolErrorDomain::Settings, "settings"},
    {ExtensionProtocolErrorDomain::Buffers, "buffers"},
    {ExtensionProtocolErrorDomain::Execution, "execution"},
    {ExtensionProtocolErrorDomain::Host, "host"},
}};

const std::array<EnumNameEntry<SharedBufferPixelType>, 4> kPixelTypes = {{
    {SharedBufferPixelType::UInt8, "uint8"},
    {SharedBufferPixelType::UInt16, "uint16"},
    {SharedBufferPixelType::Float32, "float32"},
    {SharedBufferPixelType::Float64, "float64"},
}};

const std::array<EnumNameEntry<SharedBufferPixelFormat>, 6> kPixelFormats = {{
    {SharedBufferPixelFormat::Mono, "mono"},
    {SharedBufferPixelFormat::RGB, "rgb"},
    {SharedBufferPixelFormat::BayerRGGB, "bayer_rggb"},
    {SharedBufferPixelFormat::BayerBGGR, "bayer_bggr"},
    {SharedBufferPixelFormat::BayerGRBG, "bayer_grbg"},
    {SharedBufferPixelFormat::BayerGBRG, "bayer_gbrg"},
}};

const std::array<EnumNameEntry<SharedBufferColorSpace>, 3> kColorSpaces = {{
    {SharedBufferColorSpace::Linear, "linear"},
    {SharedBufferColorSpace::SRGB, "srgb"},
    {SharedBufferColorSpace::Grayscale, "grayscale"},
}};

const std::array<EnumNameEntry<SharedBufferAccessMode>, 2> kAccessModes = {{
    {SharedBufferAccessMode::ReadOnly, "read_only"},
    {SharedBufferAccessMode::ReadWrite, "read_write"},
}};

const std::array<EnumNameEntry<SharedBufferRole>, 5> kBufferRoles = {{
    {SharedBufferRole::Source, "source"},
    {SharedBufferRole::Destination, "destination"},
    {SharedBufferRole::Preview, "preview"},
    {SharedBufferRole::Mask, "mask"},
    {SharedBufferRole::Weight, "weight"},
}};

bool requireString(const QCborMap& map, const char* key, std::string* out_value, std::string* error)
{
    const auto it = map.find(QString::fromLatin1(key));
    if (it == map.end() || !it->isString())
    {
        if (error)
        {
            *error = std::string("Missing or invalid string field: ") + key;
        }
        return false;
    }

    if (out_value)
    {
        *out_value = it->toString().toStdString();
    }
    return true;
}

bool requireInt(const QCborMap& map, const char* key, int* out_value, std::string* error)
{
    const auto it = map.find(QString::fromLatin1(key));
    if (it == map.end() || !it->isInteger())
    {
        if (error)
        {
            *error = std::string("Missing or invalid integer field: ") + key;
        }
        return false;
    }

    const qint64 value = it->toInteger();
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
    {
        if (error)
        {
            *error = std::string("Integer field is out of range: ") + key;
        }
        return false;
    }

    if (out_value)
    {
        *out_value = static_cast<int>(value);
    }
    return true;
}

bool requireUInt64(const QCborMap& map, const char* key, std::uint64_t* out_value, std::string* error)
{
    const auto it = map.find(QString::fromLatin1(key));
    if (it == map.end() || !it->isInteger())
    {
        if (error)
        {
            *error = std::string("Missing or invalid integer field: ") + key;
        }
        return false;
    }

    const qint64 value = it->toInteger();
    if (value < 0)
    {
        if (error)
        {
            *error = std::string("Negative integer field is invalid: ") + key;
        }
        return false;
    }

    if (out_value)
    {
        *out_value = static_cast<std::uint64_t>(value);
    }
    return true;
}

bool readOptionalInt(const QCborMap& map, const char* key, std::optional<int>* out_value, std::string* error)
{
    const auto it = map.find(QString::fromLatin1(key));
    if (it == map.end())
    {
        if (out_value)
        {
            *out_value = std::nullopt;
        }
        return true;
    }

    if (!it->isInteger())
    {
        if (error)
        {
            *error = std::string("Optional integer field is invalid: ") + key;
        }
        return false;
    }

    const qint64 value = it->toInteger();
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
    {
        if (error)
        {
            *error = std::string("Optional integer field is out of range: ") + key;
        }
        return false;
    }

    if (out_value)
    {
        *out_value = static_cast<int>(value);
    }
    return true;
}

bool requireStringList(const QCborMap& map, const char* key, std::vector<std::string>* out_values, std::string* error)
{
    const auto it = map.find(QString::fromLatin1(key));
    if (it == map.end() || !it->isArray())
    {
        if (error)
        {
            *error = std::string("Missing or invalid array field: ") + key;
        }
        return false;
    }

    std::vector<std::string> values;
    const auto array = it->toArray();
    values.reserve(array.size());
    for (const auto& entry : array)
    {
        if (!entry.isString())
        {
            if (error)
            {
                *error = std::string("Array field contains a non-string entry: ") + key;
            }
            return false;
        }
        values.push_back(entry.toString().toStdString());
    }

    if (out_values)
    {
        *out_values = std::move(values);
    }
    return true;
}

QCborArray toStringArray(const std::vector<std::string>& values)
{
    QCborArray array;
    for (const auto& value : values)
    {
        array.push_back(QString::fromStdString(value));
    }
    return array;
}

bool readOptionalSharedBufferDescriptorList(const QCborMap& map, const char* key,
                                            std::vector<SharedBufferDescriptor>* out_values, std::string* error)
{
    const auto it = map.find(QString::fromLatin1(key));
    if (it == map.end())
    {
        if (out_values)
        {
            out_values->clear();
        }
        return true;
    }
    if (!it->isArray())
    {
        if (error)
        {
            *error = std::string("Optional array field is invalid: ") + key;
        }
        return false;
    }

    std::vector<SharedBufferDescriptor> values;
    const auto array = it->toArray();
    values.reserve(array.size());
    for (const auto& entry : array)
    {
        SharedBufferDescriptor descriptor;
        if (!an::ui::extensions::sharedBufferDescriptorFromCborValue(entry, &descriptor, error))
        {
            if (error && !error->empty())
            {
                *error = std::string("Invalid shared buffer descriptor in field ") + key + ": " + *error;
            }
            return false;
        }
        values.push_back(std::move(descriptor));
    }

    if (out_values)
    {
        *out_values = std::move(values);
    }
    return true;
}

QCborArray sharedBufferDescriptorArray(const std::vector<SharedBufferDescriptor>& descriptors)
{
    QCborArray array;
    for (const auto& descriptor : descriptors)
    {
        array.push_back(sharedBufferDescriptorToCborMap(descriptor));
    }
    return array;
}

bool isValidMessageType(const std::string_view type) noexcept
{
    const auto dot = type.find('.');
    return dot != std::string_view::npos && dot > 0 && dot + 1 < type.size();
}

int bytesPerSample(const SharedBufferPixelType pixel_type) noexcept
{
    switch (pixel_type)
    {
    case SharedBufferPixelType::UInt8:
        return 1;
    case SharedBufferPixelType::UInt16:
        return 2;
    case SharedBufferPixelType::Float32:
        return 4;
    case SharedBufferPixelType::Float64:
        return 8;
    }

    return 0;
}

bool pixelFormatMatchesChannels(const SharedBufferDescriptor& descriptor) noexcept
{
    switch (descriptor.pixel_format)
    {
    case SharedBufferPixelFormat::RGB:
        return descriptor.channels == 3;
    case SharedBufferPixelFormat::Mono:
    case SharedBufferPixelFormat::BayerRGGB:
    case SharedBufferPixelFormat::BayerBGGR:
    case SharedBufferPixelFormat::BayerGRBG:
    case SharedBufferPixelFormat::BayerGBRG:
        return descriptor.channels == 1;
    }

    return false;
}

QCborMap mapWithoutReservedMessageKeys(const QCborMap& map)
{
    QCborMap fields = map;
    fields.remove(QStringLiteral("type"));
    fields.remove(QStringLiteral("session_id"));
    fields.remove(QStringLiteral("request_id"));
    return fields;
}

bool parseRuntimeMessageType(const ExtensionProtocolMessage& message, const std::string_view expected_type,
                             std::string* error)
{
    if (message.type != expected_type)
    {
        if (error)
        {
            *error = "Unexpected message type: " + message.type;
        }
        return false;
    }
    if (message.session_id.empty())
    {
        if (error)
        {
            *error = "Runtime protocol message requires a session_id";
        }
        return false;
    }
    return true;
}

bool parseRuntimeHeartbeatMessage(const ExtensionProtocolMessage& message, const std::string_view expected_type,
                                  int* out_sequence, std::string* error)
{
    if (!parseRuntimeMessageType(message, expected_type, error))
    {
        return false;
    }
    if (message.request_id.empty())
    {
        if (error)
        {
            *error = "Runtime heartbeat message requires a request_id";
        }
        return false;
    }
    return requireInt(message.fields, "sequence", out_sequence, error);
}

bool parseExecutionRequestMessage(const ExtensionProtocolMessage& message, const std::string_view expected_type,
                                  std::string* out_params_token, QCborMap* out_params,
                                  std::vector<SharedBufferDescriptor>* out_buffers, std::string* error)
{
    if (!parseRuntimeMessageType(message, expected_type, error))
    {
        return false;
    }
    if (message.request_id.empty())
    {
        if (error)
        {
            *error = "Execution request message requires a request_id";
        }
        return false;
    }
    if (!requireString(message.fields, "params_token", out_params_token, error))
    {
        return false;
    }

    const auto params_it = message.fields.find(QStringLiteral("params"));
    if (params_it != message.fields.end())
    {
        if (!params_it->isMap())
        {
            if (error)
            {
                *error = "Invalid map field: params";
            }
            return false;
        }
        if (out_params)
        {
            *out_params = params_it->toMap();
        }
    }
    else if (out_params)
    {
        out_params->clear();
    }

    return readOptionalSharedBufferDescriptorList(message.fields, "buffers", out_buffers, error);
}

bool parseExecutionResultLikeMessage(const ExtensionProtocolMessage& message, const std::string_view expected_type,
                                     std::string* target_request_id, std::string* error)
{
    if (!parseRuntimeMessageType(message, expected_type, error))
    {
        return false;
    }
    if (message.request_id.empty())
    {
        if (error)
        {
            *error = "Execution result message requires a request_id";
        }
        return false;
    }
    return requireString(message.fields, "target_request_id", target_request_id, error);
}

bool parseUiEventMessage(const ExtensionProtocolMessage& message, std::string* widget_id, std::string* event_name,
                         QCborValue* value, std::string* error)
{
    if (!parseRuntimeMessageType(message, "ui.event", error))
    {
        return false;
    }
    if (!requireString(message.fields, "widget_id", widget_id, error) ||
        !requireString(message.fields, "event", event_name, error))
    {
        return false;
    }

    const auto value_it = message.fields.find(QStringLiteral("value"));
    if (value_it == message.fields.end())
    {
        if (error)
        {
            *error = "Missing value field: value";
        }
        return false;
    }

    if (value)
    {
        *value = value_it.value();
    }
    return true;
}

bool parseUiValidateMessage(const ExtensionProtocolMessage& message, QCborMap* params, std::string* error)
{
    if (!parseRuntimeMessageType(message, "ui.validate", error))
    {
        return false;
    }
    if (message.request_id.empty())
    {
        if (error)
        {
            *error = "ui.validate message requires a request_id";
        }
        return false;
    }

    const auto params_it = message.fields.find(QStringLiteral("params"));
    if (params_it == message.fields.end() || !params_it->isMap())
    {
        if (error)
        {
            *error = "Missing or invalid map field: params";
        }
        return false;
    }

    if (params)
    {
        *params = params_it->toMap();
    }
    return true;
}

bool parseUiValidateResultMessage(const ExtensionProtocolMessage& message, bool* valid, QCborMap* errors_map,
                                  std::string* error)
{
    if (!parseRuntimeMessageType(message, "ui.validate.result", error))
    {
        return false;
    }
    if (message.request_id.empty())
    {
        if (error)
        {
            *error = "ui.validate.result message requires a request_id";
        }
        return false;
    }

    const auto valid_it = message.fields.find(QStringLiteral("valid"));
    if (valid_it == message.fields.end() || !valid_it->isBool())
    {
        if (error)
        {
            *error = "Missing or invalid bool field: valid";
        }
        return false;
    }
    if (valid)
    {
        *valid = valid_it->toBool();
    }

    const auto errors_it = message.fields.find(QStringLiteral("errors"));
    if (errors_it == message.fields.end())
    {
        if (errors_map)
        {
            errors_map->clear();
        }
        return true;
    }
    if (!errors_it->isMap())
    {
        if (error)
        {
            *error = "Invalid map field: errors";
        }
        return false;
    }

    const QCborMap parsed_errors = errors_it->toMap();
    for (auto it = parsed_errors.begin(); it != parsed_errors.end(); ++it)
    {
        if (!it.key().isString() || !it.value().isString())
        {
            if (error)
            {
                *error = "ui.validate.result errors must map string widget ids to string messages";
            }
            return false;
        }
    }

    if (errors_map)
    {
        *errors_map = parsed_errors;
    }
    return true;
}

bool parseViewDescribeLikeMessage(const ExtensionProtocolMessage& message, const std::string_view expected_type,
                                  std::string* out_view_id, SharedBufferDescriptor* out_source_buffer,
                                  std::vector<SharedBufferDescriptor>* out_auxiliary_buffers, QCborMap* out_metadata,
                                  QCborMap* out_display_settings, std::string* error)
{
    if (!parseRuntimeMessageType(message, expected_type, error) ||
        !requireString(message.fields, "view_id", out_view_id, error))
    {
        return false;
    }

    const auto source_it = message.fields.find(QStringLiteral("source_buffer"));
    if (source_it == message.fields.end())
    {
        if (error)
        {
            *error = "Missing source_buffer field";
        }
        return false;
    }

    if (!an::ui::extensions::sharedBufferDescriptorFromCborValue(source_it.value(), out_source_buffer, error))
    {
        if (error && !error->empty())
        {
            *error = "Invalid source_buffer field: " + *error;
        }
        return false;
    }

    if (!readOptionalSharedBufferDescriptorList(message.fields, "auxiliary_buffers", out_auxiliary_buffers, error))
    {
        return false;
    }

    const auto read_optional_map = [&message](const char* key, QCborMap* destination, std::string* out_error) -> bool {
        const auto it = message.fields.find(QString::fromLatin1(key));
        if (it == message.fields.end())
        {
            if (destination)
            {
                destination->clear();
            }
            return true;
        }

        if (!it->isMap())
        {
            if (out_error)
            {
                *out_error = std::string("Optional map field is invalid: ") + key;
            }
            return false;
        }

        if (destination)
        {
            *destination = it->toMap();
        }
        return true;
    };

    return read_optional_map("metadata", out_metadata, error) &&
           read_optional_map("display_settings", out_display_settings, error);
}

bool parseViewLifecycleMessage(const ExtensionProtocolMessage& message, const std::string_view expected_type,
                               std::string* out_view_id, std::string* out_view_name, std::string* out_file_name,
                               std::string* out_selector_tooltip, std::string* error)
{
    if (!parseRuntimeMessageType(message, expected_type, error) ||
        !requireString(message.fields, "view_id", out_view_id, error))
    {
        return false;
    }

    const auto read_optional_string = [&message](const char* key, std::string* destination,
                                                 std::string* out_error) -> bool {
        const auto it = message.fields.find(QString::fromLatin1(key));
        if (it == message.fields.end())
        {
            if (destination)
            {
                destination->clear();
            }
            return true;
        }

        if (!it->isString())
        {
            if (out_error)
            {
                *out_error = std::string("Optional string field is invalid: ") + key;
            }
            return false;
        }

        if (destination)
        {
            *destination = it->toString().toStdString();
        }
        return true;
    };

    return read_optional_string("view_name", out_view_name, error) &&
           read_optional_string("file_name", out_file_name, error) &&
           read_optional_string("selector_tooltip", out_selector_tooltip, error);
}

bool parseThemeMessage(const ExtensionProtocolMessage& message, const std::string_view expected_type,
                       std::string* out_theme_name, QCborMap* out_tokens, std::string* error)
{
    if (!parseRuntimeMessageType(message, expected_type, error))
    {
        return false;
    }

    const auto theme_name_it = message.fields.find(QStringLiteral("theme_name"));
    if (theme_name_it != message.fields.end())
    {
        if (!theme_name_it->isString())
        {
            if (error)
            {
                *error = "theme_name must be a string when present";
            }
            return false;
        }
        if (out_theme_name)
        {
            *out_theme_name = theme_name_it->toString().toStdString();
        }
    }
    else if (out_theme_name)
    {
        out_theme_name->clear();
    }

    const auto tokens_it = message.fields.find(QStringLiteral("tokens"));
    if (tokens_it == message.fields.end() || !tokens_it->isMap())
    {
        if (error)
        {
            *error = "Missing or invalid map field: tokens";
        }
        return false;
    }

    if (out_tokens)
    {
        *out_tokens = tokens_it->toMap();
    }
    return true;
}

// The first key a map anywhere inside the value states twice, in CBOR's diagnostic notation; empty when every map's
// keys are distinct. CBOR leaves what a repeated key means to the protocol, and a reader that took the first and
// carried the rest would hand a message on otherwise than it read it, so this protocol refuses one. The walk keeps its
// own stack, so a value nested as deeply as the parser admits costs no recursion here.
std::string firstRepeatedKey(const QCborValue& value)
{
    std::vector<QCborValue> pending{value};
    std::vector<QCborValue> keys;
    while (!pending.empty())
    {
        QCborValue current = std::move(pending.back());
        pending.pop_back();
        while (current.isTag())
        {
            current = current.taggedValue();
        }
        if (current.isArray())
        {
            const QCborArray array = current.toArray();
            for (const QCborValue& element : array)
            {
                pending.push_back(element);
            }
        }
        else if (current.isMap())
        {
            const QCborMap map = current.toMap();
            keys.clear();
            for (auto entry = map.cbegin(); entry != map.cend(); ++entry)
            {
                keys.push_back(entry.key());
                pending.push_back(entry.value());
            }
            std::sort(keys.begin(), keys.end(),
                      [](const QCborValue& left, const QCborValue& right) { return left.compare(right) < 0; });
            const auto repeated =
                std::adjacent_find(keys.begin(), keys.end(), [](const QCborValue& left, const QCborValue& right) {
                    return left.compare(right) == 0;
                });
            if (repeated != keys.end())
            {
                return repeated->toDiagnosticNotation().toStdString();
            }
        }
    }
    return {};
}

} // anonymous namespace

namespace an::ui::extensions
{

bool ExtensionProtocolError::valid() const noexcept
{
    return isValidProtocolErrorCode(code);
}

ProtocolCompatibilityResult negotiateProtocolVersion(const int supported_version, const int peer_version)
{
    ProtocolCompatibilityResult result;
    if (supported_version <= 0 || peer_version <= 0)
    {
        result.state = ProtocolCompatibilityState::Invalid;
        result.diagnostic = "Protocol versions must be positive integers";
        return result;
    }

    if (supported_version == peer_version)
    {
        result.state = ProtocolCompatibilityState::Compatible;
        result.negotiated_version = supported_version;
        return result;
    }

    if (peer_version < supported_version)
    {
        result.state = ProtocolCompatibilityState::PeerTooOld;
        result.diagnostic = "Peer protocol version is older than the supported host version";
        return result;
    }

    result.state = ProtocolCompatibilityState::PeerTooNew;
    result.diagnostic = "Peer protocol version is newer than the supported host version";
    return result;
}

int makeProtocolErrorCode(const ExtensionProtocolErrorDomain domain, const int local_code) noexcept
{
    if (local_code < 0 || local_code > 999)
    {
        return 0;
    }

    switch (domain)
    {
    case ExtensionProtocolErrorDomain::Runtime:
        return 1000 + local_code;
    case ExtensionProtocolErrorDomain::Logging:
        return 2000 + local_code;
    case ExtensionProtocolErrorDomain::Settings:
        return 3000 + local_code;
    case ExtensionProtocolErrorDomain::Buffers:
        return 4000 + local_code;
    case ExtensionProtocolErrorDomain::Execution:
        return 5000 + local_code;
    case ExtensionProtocolErrorDomain::Host:
        return 6000 + local_code;
    case ExtensionProtocolErrorDomain::Invalid:
        break;
    }

    return 0;
}

bool isValidProtocolErrorCode(const int code) noexcept
{
    return code >= 1000 && code <= 6999;
}

ExtensionProtocolErrorDomain classifyProtocolErrorCode(const int code) noexcept
{
    if (code >= 1000 && code <= 1999)
    {
        return ExtensionProtocolErrorDomain::Runtime;
    }
    if (code >= 2000 && code <= 2999)
    {
        return ExtensionProtocolErrorDomain::Logging;
    }
    if (code >= 3000 && code <= 3999)
    {
        return ExtensionProtocolErrorDomain::Settings;
    }
    if (code >= 4000 && code <= 4999)
    {
        return ExtensionProtocolErrorDomain::Buffers;
    }
    if (code >= 5000 && code <= 5999)
    {
        return ExtensionProtocolErrorDomain::Execution;
    }
    if (code >= 6000 && code <= 6999)
    {
        return ExtensionProtocolErrorDomain::Host;
    }

    return ExtensionProtocolErrorDomain::Invalid;
}

std::string formatProtocolErrorCode(const int code)
{
    if (!isValidProtocolErrorCode(code))
    {
        return "E0000";
    }

    return fmt::format("E{:04d}", code);
}

std::string_view protocolErrorDomainName(const ExtensionProtocolErrorDomain domain) noexcept
{
    return enumName(domain, kErrorDomains);
}

std::string_view sharedBufferPixelTypeName(const SharedBufferPixelType value) noexcept
{
    return enumName(value, kPixelTypes);
}

std::string_view sharedBufferPixelFormatName(const SharedBufferPixelFormat value) noexcept
{
    return enumName(value, kPixelFormats);
}

std::string_view sharedBufferColorSpaceName(const SharedBufferColorSpace value) noexcept
{
    return enumName(value, kColorSpaces);
}

std::string_view sharedBufferAccessModeName(const SharedBufferAccessMode value) noexcept
{
    return enumName(value, kAccessModes);
}

std::string_view sharedBufferRoleName(const SharedBufferRole value) noexcept
{
    return enumName(value, kBufferRoles);
}

QCborMap protocolErrorToCborMap(const ExtensionProtocolError& error)
{
    QCborMap map;
    map[QStringLiteral("code")] = error.code;
    map[QStringLiteral("message")] = QString::fromStdString(error.message);
    if (!error.details.empty())
    {
        map[QStringLiteral("details")] = QString::fromStdString(error.details);
    }
    return map;
}

bool protocolErrorFromCborValue(const QCborValue& value, ExtensionProtocolError* out_error, std::string* error)
{
    if (!value.isMap())
    {
        if (error)
        {
            *error = "Protocol error value must be a map";
        }
        return false;
    }

    const auto map = value.toMap();
    ExtensionProtocolError parsed;
    if (!requireInt(map, "code", &parsed.code, error) || !requireString(map, "message", &parsed.message, error))
    {
        return false;
    }

    const auto details_it = map.find(QStringLiteral("details"));
    if (details_it != map.end())
    {
        if (!details_it->isString())
        {
            if (error)
            {
                *error = "Protocol error details must be a string";
            }
            return false;
        }
        parsed.details = details_it->toString().toStdString();
    }

    if (!parsed.valid())
    {
        if (error)
        {
            *error = "Protocol error code is outside the supported 1xxx-6xxx ranges";
        }
        return false;
    }

    if (out_error)
    {
        *out_error = std::move(parsed);
    }
    return true;
}

QCborMap protocolMessageToCborMap(const ExtensionProtocolMessage& message)
{
    QCborMap map = message.fields;
    map[QStringLiteral("type")] = QString::fromStdString(message.type);
    map[QStringLiteral("session_id")] = QString::fromStdString(message.session_id);
    if (!message.request_id.empty())
    {
        map[QStringLiteral("request_id")] = QString::fromStdString(message.request_id);
    }
    return map;
}

bool protocolMessageFromCborValue(const QCborValue& value, ExtensionProtocolMessage* out_message, std::string* error)
{
    if (!value.isMap())
    {
        if (error)
        {
            *error = "Protocol message payload must be a CBOR map";
        }
        return false;
    }

    const auto map = value.toMap();
    ExtensionProtocolMessage message;
    if (!requireString(map, "type", &message.type, error) ||
        !requireString(map, "session_id", &message.session_id, error))
    {
        return false;
    }
    if (!isValidMessageType(message.type))
    {
        if (error)
        {
            *error = "Protocol message type must use the namespace.message form";
        }
        return false;
    }

    const auto request_id_it = map.find(QStringLiteral("request_id"));
    if (request_id_it != map.end())
    {
        if (!request_id_it->isString())
        {
            if (error)
            {
                *error = "Protocol request_id must be a string";
            }
            return false;
        }
        message.request_id = request_id_it->toString().toStdString();
    }

    message.fields = mapWithoutReservedMessageKeys(map);
    if (out_message)
    {
        *out_message = std::move(message);
    }
    return true;
}

QByteArray serializeProtocolMessage(const ExtensionProtocolMessage& message, std::string* error)
{
    if (!isValidMessageType(message.type))
    {
        if (error)
        {
            *error = "Protocol message type must use the namespace.message form";
        }
        return {};
    }
    if (message.session_id.empty())
    {
        if (error)
        {
            *error = "Protocol message requires a session_id";
        }
        return {};
    }

    return QCborValue(protocolMessageToCborMap(message)).toCbor();
}

bool deserializeProtocolMessage(const QByteArray& cbor_payload, ExtensionProtocolMessage* out_message,
                                std::string* error)
{
    QCborParserError parser_error;
    const QCborValue value = QCborValue::fromCbor(cbor_payload, &parser_error);
    if (parser_error.error != QCborError::NoError)
    {
        if (error)
        {
            *error = "Failed to parse CBOR payload";
        }
        return false;
    }
    if (const std::string repeated = firstRepeatedKey(value); !repeated.empty())
    {
        if (error)
        {
            *error = "Protocol message repeats the key " + repeated + " in one map";
        }
        return false;
    }

    return protocolMessageFromCborValue(value, out_message, error);
}

QByteArray frameControlPayload(const QByteArray& cbor_payload, std::string* error)
{
    if (cbor_payload.size() < 0 || static_cast<std::uint32_t>(cbor_payload.size()) > kMaxControlMessageBytes)
    {
        if (error)
        {
            *error = fmt::format("Control payload exceeds {} bytes", kMaxControlMessageBytes);
        }
        return {};
    }

    QByteArray framed;
    framed.resize(static_cast<int>(sizeof(std::uint32_t)) + cbor_payload.size());
    const quint32 encoded_length = qToBigEndian(static_cast<quint32>(cbor_payload.size()));
    std::memcpy(framed.data(), &encoded_length, sizeof(encoded_length));
    if (!cbor_payload.isEmpty())
    {
        std::memcpy(framed.data() + sizeof(encoded_length), cbor_payload.constData(),
                    static_cast<std::size_t>(cbor_payload.size()));
    }
    return framed;
}

QByteArray frameProtocolMessage(const ExtensionProtocolMessage& message, std::string* error)
{
    const QByteArray payload = serializeProtocolMessage(message, error);
    if (payload.isEmpty() && (error && !error->empty()))
    {
        return {};
    }

    return frameControlPayload(payload, error);
}

ProtocolFrameDecodeStatus tryConsumeFramedControlPayload(QByteArray* buffered_bytes, QByteArray* cbor_payload,
                                                         std::string* error)
{
    if (!buffered_bytes)
    {
        if (error)
        {
            *error = "Buffered input cannot be null";
        }
        return ProtocolFrameDecodeStatus::InvalidFrame;
    }

    if (buffered_bytes->size() < static_cast<int>(sizeof(std::uint32_t)))
    {
        return ProtocolFrameDecodeStatus::NeedMoreData;
    }

    quint32 encoded_length = 0;
    std::memcpy(&encoded_length, buffered_bytes->constData(), sizeof(encoded_length));
    const quint32 payload_size = qFromBigEndian(encoded_length);
    if (payload_size > kMaxControlMessageBytes)
    {
        if (error)
        {
            *error = fmt::format("Control payload exceeds {} bytes", kMaxControlMessageBytes);
        }
        return ProtocolFrameDecodeStatus::InvalidFrame;
    }

    const qsizetype total_size = static_cast<qsizetype>(sizeof(std::uint32_t)) + payload_size;
    if (buffered_bytes->size() < total_size)
    {
        return ProtocolFrameDecodeStatus::NeedMoreData;
    }

    if (cbor_payload)
    {
        *cbor_payload = buffered_bytes->mid(sizeof(std::uint32_t), payload_size);
    }
    buffered_bytes->remove(0, total_size);
    return ProtocolFrameDecodeStatus::Complete;
}

ProtocolFrameDecodeStatus tryConsumeFramedProtocolMessage(QByteArray* buffered_bytes,
                                                          ExtensionProtocolMessage* out_message, std::string* error)
{
    QByteArray payload;
    const auto status = tryConsumeFramedControlPayload(buffered_bytes, &payload, error);
    if (status != ProtocolFrameDecodeStatus::Complete)
    {
        return status;
    }

    if (!deserializeProtocolMessage(payload, out_message, error))
    {
        return ProtocolFrameDecodeStatus::InvalidFrame;
    }

    return ProtocolFrameDecodeStatus::Complete;
}

ExtensionProtocolMessage toProtocolMessage(const RuntimeHelloMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "runtime.hello";
    protocol.session_id = message.session_id;
    protocol.fields[QStringLiteral("extension_id")] = QString::fromStdString(message.extension_id);
    protocol.fields[QStringLiteral("protocol_version")] = message.protocol_version;
    protocol.fields[QStringLiteral("sdk_version")] = message.sdk_version;
    protocol.fields[QStringLiteral("sdk_backend")] = QString::fromStdString(message.sdk_backend);
    protocol.fields[QStringLiteral("host_version")] = QString::fromStdString(message.host_version);
    protocol.fields[QStringLiteral("capabilities")] = toStringArray(message.capabilities);
    protocol.fields[QStringLiteral("session_secret_proof")] = QString::fromStdString(message.session_secret_proof);
    if (message.native_process_window)
    {
        protocol.fields[QStringLiteral("native_process_window")] = true;
    }
    if (message.bootstrap_status_messages)
    {
        protocol.fields[QStringLiteral("bootstrap_status_messages")] = true;
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const RuntimeHelloAckMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "runtime.hello_ack";
    protocol.session_id = message.session_id;
    protocol.fields[QStringLiteral("accepted")] = message.accepted;
    protocol.fields[QStringLiteral("protocol_version")] = message.protocol_version;
    protocol.fields[QStringLiteral("sdk_version")] = message.sdk_version;
    protocol.fields[QStringLiteral("host_version")] = QString::fromStdString(message.host_version);
    protocol.fields[QStringLiteral("heartbeat_interval_ms")] = message.heartbeat_interval_ms;
    protocol.fields[QStringLiteral("heartbeat_miss_limit")] = message.heartbeat_miss_limit;
    protocol.fields[QStringLiteral("cancel_grace_period_ms")] = message.cancel_grace_period_ms;
    protocol.fields[QStringLiteral("capabilities")] = toStringArray(message.capabilities);
    if (message.error.has_value())
    {
        protocol.fields[QStringLiteral("error")] = protocolErrorToCborMap(*message.error);
    }
    if (message.native_process_window)
    {
        protocol.fields[QStringLiteral("native_process_window")] = true;
    }
    if (message.bootstrap_status_messages)
    {
        protocol.fields[QStringLiteral("bootstrap_status_messages")] = true;
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const RuntimePingMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "runtime.ping";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("sequence")] = message.sequence;
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const RuntimePongMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "runtime.pong";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("sequence")] = message.sequence;
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ExecutionExecuteMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "execution.execute";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("params_token")] = QString::fromStdString(message.params_token);
    if (!message.params.isEmpty())
    {
        protocol.fields[QStringLiteral("params")] = message.params;
    }
    if (!message.buffers.empty())
    {
        protocol.fields[QStringLiteral("buffers")] = sharedBufferDescriptorArray(message.buffers);
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ExecutionPreviewMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "execution.preview";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("params_token")] = QString::fromStdString(message.params_token);
    if (!message.params.isEmpty())
    {
        protocol.fields[QStringLiteral("params")] = message.params;
    }
    if (!message.buffers.empty())
    {
        protocol.fields[QStringLiteral("buffers")] = sharedBufferDescriptorArray(message.buffers);
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ExecutionCancelMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "execution.cancel";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("target_request_id")] = QString::fromStdString(message.target_request_id);
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ExecutionResultMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "execution.result";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("target_request_id")] = QString::fromStdString(message.target_request_id);
    protocol.fields[QStringLiteral("result_kind")] = QString::fromStdString(message.result_kind);
    protocol.fields[QStringLiteral("status")] = QString::fromStdString(message.status);
    protocol.fields[QStringLiteral("detail")] = QString::fromStdString(message.detail);
    if (!message.history_step_name.empty())
    {
        protocol.fields[QStringLiteral("history_step_name")] = QString::fromStdString(message.history_step_name);
    }
    if (!message.history_step_description.empty())
    {
        protocol.fields[QStringLiteral("history_step_description")] =
            QString::fromStdString(message.history_step_description);
    }
    if (!message.output_buffers.empty())
    {
        protocol.fields[QStringLiteral("output_buffers")] = sharedBufferDescriptorArray(message.output_buffers);
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const UiEventMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "ui.event";
    protocol.session_id = message.session_id;
    protocol.fields[QStringLiteral("widget_id")] = QString::fromStdString(message.widget_id);
    protocol.fields[QStringLiteral("event")] = QString::fromStdString(message.event_name);
    protocol.fields[QStringLiteral("value")] = message.value;
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const UiValidateMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "ui.validate";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("params")] = message.params;
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const UiValidateResultMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "ui.validate.result";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("valid")] = message.valid;
    if (!message.errors.isEmpty())
    {
        protocol.fields[QStringLiteral("errors")] = message.errors;
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ViewDescribeMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.describe";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("view_id")] = QString::fromStdString(message.view_id);
    if (!message.view_name.empty())
    {
        protocol.fields[QStringLiteral("view_name")] = QString::fromStdString(message.view_name);
    }
    if (!message.file_name.empty())
    {
        protocol.fields[QStringLiteral("file_name")] = QString::fromStdString(message.file_name);
    }
    protocol.fields[QStringLiteral("source_buffer")] = sharedBufferDescriptorToCborMap(message.source_buffer);
    if (!message.auxiliary_buffers.empty())
    {
        protocol.fields[QStringLiteral("auxiliary_buffers")] = sharedBufferDescriptorArray(message.auxiliary_buffers);
    }
    if (!message.metadata.isEmpty())
    {
        protocol.fields[QStringLiteral("metadata")] = message.metadata;
    }
    if (!message.display_settings.isEmpty())
    {
        protocol.fields[QStringLiteral("display_settings")] = message.display_settings;
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ViewCommitMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.commit";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("view_id")] = QString::fromStdString(message.view_id);
    if (!message.history_step_name.empty())
    {
        protocol.fields[QStringLiteral("history_step_name")] = QString::fromStdString(message.history_step_name);
    }
    if (!message.history_step_description.empty())
    {
        protocol.fields[QStringLiteral("history_step_description")] =
            QString::fromStdString(message.history_step_description);
    }
    if (message.allow_resized_output)
    {
        protocol.fields[QStringLiteral("allow_resized_output")] = true;
    }
    if (!message.params.isEmpty())
    {
        protocol.fields[QStringLiteral("params")] = message.params;
    }
    if (!message.result_buffers.empty())
    {
        protocol.fields[QStringLiteral("result_buffers")] = sharedBufferDescriptorArray(message.result_buffers);
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ViewUpdatedMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.updated";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("view_id")] = QString::fromStdString(message.view_id);
    protocol.fields[QStringLiteral("source_buffer")] = sharedBufferDescriptorToCborMap(message.source_buffer);
    if (!message.auxiliary_buffers.empty())
    {
        protocol.fields[QStringLiteral("auxiliary_buffers")] = sharedBufferDescriptorArray(message.auxiliary_buffers);
    }
    if (!message.metadata.isEmpty())
    {
        protocol.fields[QStringLiteral("metadata")] = message.metadata;
    }
    if (!message.display_settings.isEmpty())
    {
        protocol.fields[QStringLiteral("display_settings")] = message.display_settings;
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ViewCreatedMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.created";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("view_id")] = QString::fromStdString(message.view_id);
    if (!message.view_name.empty())
    {
        protocol.fields[QStringLiteral("view_name")] = QString::fromStdString(message.view_name);
    }
    if (!message.file_name.empty())
    {
        protocol.fields[QStringLiteral("file_name")] = QString::fromStdString(message.file_name);
    }
    if (!message.selector_tooltip.empty())
    {
        protocol.fields[QStringLiteral("selector_tooltip")] = QString::fromStdString(message.selector_tooltip);
    }
    if (message.width.has_value())
    {
        protocol.fields[QStringLiteral("width")] = *message.width;
    }
    if (message.height.has_value())
    {
        protocol.fields[QStringLiteral("height")] = *message.height;
    }
    if (message.channels.has_value())
    {
        protocol.fields[QStringLiteral("channels")] = *message.channels;
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ViewDestroyedMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.destroyed";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("view_id")] = QString::fromStdString(message.view_id);
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ViewRenamedMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.renamed";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("view_id")] = QString::fromStdString(message.view_id);
    if (!message.view_name.empty())
    {
        protocol.fields[QStringLiteral("view_name")] = QString::fromStdString(message.view_name);
    }
    if (!message.file_name.empty())
    {
        protocol.fields[QStringLiteral("file_name")] = QString::fromStdString(message.file_name);
    }
    if (!message.selector_tooltip.empty())
    {
        protocol.fields[QStringLiteral("selector_tooltip")] = QString::fromStdString(message.selector_tooltip);
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ThemeDescribeMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "theme.describe";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    if (!message.theme_name.empty())
    {
        protocol.fields[QStringLiteral("theme_name")] = QString::fromStdString(message.theme_name);
    }
    protocol.fields[QStringLiteral("tokens")] = message.tokens;
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const ThemeChangedMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "theme.changed";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    if (!message.theme_name.empty())
    {
        protocol.fields[QStringLiteral("theme_name")] = QString::fromStdString(message.theme_name);
    }
    protocol.fields[QStringLiteral("tokens")] = message.tokens;
    return protocol;
}

bool runtimeHelloFromProtocolMessage(const ExtensionProtocolMessage& message, RuntimeHelloMessage* out_message,
                                     std::string* error)
{
    if (!parseRuntimeMessageType(message, "runtime.hello", error))
    {
        return false;
    }

    RuntimeHelloMessage parsed;
    parsed.session_id = message.session_id;
    if (!requireString(message.fields, "extension_id", &parsed.extension_id, error) ||
        !requireInt(message.fields, "protocol_version", &parsed.protocol_version, error) ||
        !requireInt(message.fields, "sdk_version", &parsed.sdk_version, error) ||
        !requireString(message.fields, "sdk_backend", &parsed.sdk_backend, error) ||
        !requireString(message.fields, "host_version", &parsed.host_version, error) ||
        !requireStringList(message.fields, "capabilities", &parsed.capabilities, error) ||
        !requireString(message.fields, "session_secret_proof", &parsed.session_secret_proof, error))
    {
        return false;
    }

    const auto npw_it = message.fields.find(QStringLiteral("native_process_window"));
    if (npw_it != message.fields.end() && npw_it->isBool())
    {
        parsed.native_process_window = npw_it->toBool();
    }
    const auto bootstrap_status_it = message.fields.find(QStringLiteral("bootstrap_status_messages"));
    if (bootstrap_status_it != message.fields.end() && bootstrap_status_it->isBool())
    {
        parsed.bootstrap_status_messages = bootstrap_status_it->toBool();
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool runtimeHelloAckFromProtocolMessage(const ExtensionProtocolMessage& message, RuntimeHelloAckMessage* out_message,
                                        std::string* error)
{
    if (!parseRuntimeMessageType(message, "runtime.hello_ack", error))
    {
        return false;
    }

    RuntimeHelloAckMessage parsed;
    parsed.session_id = message.session_id;

    const auto accepted_it = message.fields.find(QStringLiteral("accepted"));
    if (accepted_it == message.fields.end() || !accepted_it->isBool())
    {
        if (error)
        {
            *error = "Missing or invalid bool field: accepted";
        }
        return false;
    }
    parsed.accepted = accepted_it->toBool();

    if (!requireInt(message.fields, "protocol_version", &parsed.protocol_version, error) ||
        !requireInt(message.fields, "sdk_version", &parsed.sdk_version, error) ||
        !requireString(message.fields, "host_version", &parsed.host_version, error) ||
        !requireInt(message.fields, "heartbeat_interval_ms", &parsed.heartbeat_interval_ms, error) ||
        !requireInt(message.fields, "heartbeat_miss_limit", &parsed.heartbeat_miss_limit, error) ||
        !requireInt(message.fields, "cancel_grace_period_ms", &parsed.cancel_grace_period_ms, error) ||
        !requireStringList(message.fields, "capabilities", &parsed.capabilities, error))
    {
        return false;
    }

    const auto error_it = message.fields.find(QStringLiteral("error"));
    if (error_it != message.fields.end())
    {
        ExtensionProtocolError protocol_error;
        if (!protocolErrorFromCborValue(error_it.value(), &protocol_error, error))
        {
            return false;
        }
        parsed.error = protocol_error;
    }

    const auto npw_it = message.fields.find(QStringLiteral("native_process_window"));
    if (npw_it != message.fields.end() && npw_it->isBool())
    {
        parsed.native_process_window = npw_it->toBool();
    }
    const auto bootstrap_status_it = message.fields.find(QStringLiteral("bootstrap_status_messages"));
    if (bootstrap_status_it != message.fields.end() && bootstrap_status_it->isBool())
    {
        parsed.bootstrap_status_messages = bootstrap_status_it->toBool();
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool runtimePingFromProtocolMessage(const ExtensionProtocolMessage& message, RuntimePingMessage* out_message,
                                    std::string* error)
{
    RuntimePingMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseRuntimeHeartbeatMessage(message, "runtime.ping", &parsed.sequence, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool runtimePongFromProtocolMessage(const ExtensionProtocolMessage& message, RuntimePongMessage* out_message,
                                    std::string* error)
{
    RuntimePongMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseRuntimeHeartbeatMessage(message, "runtime.pong", &parsed.sequence, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool executionExecuteFromProtocolMessage(const ExtensionProtocolMessage& message, ExecutionExecuteMessage* out_message,
                                         std::string* error)
{
    ExecutionExecuteMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseExecutionRequestMessage(message, "execution.execute", &parsed.params_token, &parsed.params,
                                      &parsed.buffers, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool executionPreviewFromProtocolMessage(const ExtensionProtocolMessage& message, ExecutionPreviewMessage* out_message,
                                         std::string* error)
{
    ExecutionPreviewMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseExecutionRequestMessage(message, "execution.preview", &parsed.params_token, &parsed.params,
                                      &parsed.buffers, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool executionCancelFromProtocolMessage(const ExtensionProtocolMessage& message, ExecutionCancelMessage* out_message,
                                        std::string* error)
{
    ExecutionCancelMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseExecutionResultLikeMessage(message, "execution.cancel", &parsed.target_request_id, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool executionResultFromProtocolMessage(const ExtensionProtocolMessage& message, ExecutionResultMessage* out_message,
                                        std::string* error)
{
    ExecutionResultMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseExecutionResultLikeMessage(message, "execution.result", &parsed.target_request_id, error) ||
        !requireString(message.fields, "result_kind", &parsed.result_kind, error) ||
        !requireString(message.fields, "status", &parsed.status, error) ||
        !requireString(message.fields, "detail", &parsed.detail, error))
    {
        return false;
    }

    const auto read_optional_string = [&message](const char* key, std::string* out_value) {
        const auto it = message.fields.find(QString::fromLatin1(key));
        if (it != message.fields.end() && it->isString())
        {
            *out_value = it->toString().toStdString();
        }
    };
    read_optional_string("history_step_name", &parsed.history_step_name);
    read_optional_string("history_step_description", &parsed.history_step_description);
    if (!readOptionalSharedBufferDescriptorList(message.fields, "output_buffers", &parsed.output_buffers, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool uiEventFromProtocolMessage(const ExtensionProtocolMessage& message, UiEventMessage* out_message,
                                std::string* error)
{
    UiEventMessage parsed;
    parsed.session_id = message.session_id;
    if (!parseUiEventMessage(message, &parsed.widget_id, &parsed.event_name, &parsed.value, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool uiValidateFromProtocolMessage(const ExtensionProtocolMessage& message, UiValidateMessage* out_message,
                                   std::string* error)
{
    UiValidateMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseUiValidateMessage(message, &parsed.params, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool uiValidateResultFromProtocolMessage(const ExtensionProtocolMessage& message, UiValidateResultMessage* out_message,
                                         std::string* error)
{
    UiValidateResultMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseUiValidateResultMessage(message, &parsed.valid, &parsed.errors, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool viewDescribeFromProtocolMessage(const ExtensionProtocolMessage& message, ViewDescribeMessage* out_message,
                                     std::string* error)
{
    ViewDescribeMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseViewDescribeLikeMessage(message, "view.describe", &parsed.view_id, &parsed.source_buffer,
                                      &parsed.auxiliary_buffers, &parsed.metadata, &parsed.display_settings, error))
    {
        return false;
    }

    // view.describe also carries the optional lifecycle fields (view_name,
    // file_name) that view.created/view.renamed share.  Parse them without
    // re-checking message type or view_id, which parseViewDescribeLikeMessage
    // already validated.
    const auto read_optional_string = [&message](const char* key, std::string* destination) -> void {
        const auto it = message.fields.find(QString::fromLatin1(key));
        if (it != message.fields.end() && it->isString() && destination)
        {
            *destination = it->toString().toStdString();
        }
    };
    read_optional_string("view_name", &parsed.view_name);
    read_optional_string("file_name", &parsed.file_name);

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool viewCommitFromProtocolMessage(const ExtensionProtocolMessage& message, ViewCommitMessage* out_message,
                                   std::string* error)
{
    ViewCommitMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseRuntimeMessageType(message, "view.commit", error) ||
        !requireString(message.fields, "view_id", &parsed.view_id, error))
    {
        return false;
    }

    const auto read_optional_string = [&message](const char* key, std::string* destination) {
        const auto it = message.fields.find(QString::fromLatin1(key));
        if (it != message.fields.end() && it->isString())
        {
            *destination = it->toString().toStdString();
        }
    };
    read_optional_string("history_step_name", &parsed.history_step_name);
    read_optional_string("history_step_description", &parsed.history_step_description);

    const auto allow_resized_output_it = message.fields.find(QStringLiteral("allow_resized_output"));
    if (allow_resized_output_it != message.fields.end())
    {
        if (!allow_resized_output_it->isBool())
        {
            if (error)
            {
                *error = "Optional bool field is invalid: allow_resized_output";
            }
            return false;
        }
        parsed.allow_resized_output = allow_resized_output_it->toBool();
    }

    const auto params_it = message.fields.find(QStringLiteral("params"));
    if (params_it != message.fields.end())
    {
        if (!params_it->isMap())
        {
            if (error)
            {
                *error = "Optional map field is invalid: params";
            }
            return false;
        }
        parsed.params = params_it->toMap();
    }

    if (!readOptionalSharedBufferDescriptorList(message.fields, "result_buffers", &parsed.result_buffers, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool viewUpdatedFromProtocolMessage(const ExtensionProtocolMessage& message, ViewUpdatedMessage* out_message,
                                    std::string* error)
{
    ViewUpdatedMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseViewDescribeLikeMessage(message, "view.updated", &parsed.view_id, &parsed.source_buffer,
                                      &parsed.auxiliary_buffers, &parsed.metadata, &parsed.display_settings, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool viewCreatedFromProtocolMessage(const ExtensionProtocolMessage& message, ViewCreatedMessage* out_message,
                                    std::string* error)
{
    ViewCreatedMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseViewLifecycleMessage(message, "view.created", &parsed.view_id, &parsed.view_name, &parsed.file_name,
                                   &parsed.selector_tooltip, error))
    {
        return false;
    }

    auto read_optional_int = [&](const char* key, std::optional<int>* out_value) -> bool {
        const auto it = message.fields.find(QString::fromLatin1(key));
        if (it == message.fields.end())
        {
            return true;
        }
        if (!it->isInteger())
        {
            if (error)
            {
                *error = std::string("view.created.") + key + " must be an integer when present";
            }
            return false;
        }

        *out_value = static_cast<int>(it->toInteger());
        return true;
    };

    if (!read_optional_int("width", &parsed.width) || !read_optional_int("height", &parsed.height) ||
        !read_optional_int("channels", &parsed.channels))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool viewDestroyedFromProtocolMessage(const ExtensionProtocolMessage& message, ViewDestroyedMessage* out_message,
                                      std::string* error)
{
    ViewDestroyedMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseRuntimeMessageType(message, "view.destroyed", error) ||
        !requireString(message.fields, "view_id", &parsed.view_id, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool viewRenamedFromProtocolMessage(const ExtensionProtocolMessage& message, ViewRenamedMessage* out_message,
                                    std::string* error)
{
    ViewRenamedMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseViewLifecycleMessage(message, "view.renamed", &parsed.view_id, &parsed.view_name, &parsed.file_name,
                                   &parsed.selector_tooltip, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool themeDescribeFromProtocolMessage(const ExtensionProtocolMessage& message, ThemeDescribeMessage* out_message,
                                      std::string* error)
{
    ThemeDescribeMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseThemeMessage(message, "theme.describe", &parsed.theme_name, &parsed.tokens, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool themeChangedFromProtocolMessage(const ExtensionProtocolMessage& message, ThemeChangedMessage* out_message,
                                     std::string* error)
{
    ThemeChangedMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    if (!parseThemeMessage(message, "theme.changed", &parsed.theme_name, &parsed.tokens, error))
    {
        return false;
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

ExtensionProtocolMessage toProtocolMessage(const SessionActivityMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "session.activity";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("running")] = message.running;
    if (message.progress.has_value())
    {
        protocol.fields[QStringLiteral("progress")] = *message.progress;
    }
    if (!message.text.empty())
    {
        protocol.fields[QStringLiteral("text")] = QString::fromStdString(message.text);
    }
    if (!message.outcome.empty())
    {
        protocol.fields[QStringLiteral("outcome")] = QString::fromStdString(message.outcome);
    }
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const WindowRaiseMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "window.raise";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    return protocol;
}

bool sessionActivityFromProtocolMessage(const ExtensionProtocolMessage& message, SessionActivityMessage* out_message,
                                        std::string* error)
{
    const auto refuse = [error](const char* reason) {
        if (error)
        {
            *error = reason;
        }
        return false;
    };
    if (!parseRuntimeMessageType(message, "session.activity", error))
    {
        return false;
    }

    SessionActivityMessage parsed;
    parsed.session_id = message.session_id;
    parsed.request_id = message.request_id;
    const auto running = message.fields.find(QStringLiteral("running"));
    if (running == message.fields.end() || !running->isBool())
    {
        return refuse("session.activity requires a boolean field: running");
    }
    parsed.running = running->toBool();

    if (const auto progress = message.fields.find(QStringLiteral("progress")); progress != message.fields.end())
    {
        if (!progress->isDouble() && !progress->isInteger())
        {
            return refuse("session.activity progress must be a number");
        }
        const double value = progress->toDouble();
        if (!std::isfinite(value) || value < 0.0 || value > 1.0)
        {
            return refuse("session.activity progress must be from 0 to 1");
        }
        if (!parsed.running)
        {
            return refuse("session.activity states a progress only while a run is on its way");
        }
        parsed.progress = value;
    }

    if (const auto text = message.fields.find(QStringLiteral("text")); text != message.fields.end())
    {
        if (!text->isString())
        {
            return refuse("session.activity text must be a string");
        }
        const QString value = text->toString();
        if (static_cast<std::size_t>(value.size()) > kSessionActivityTextLimit)
        {
            return refuse("session.activity text is longer than its limit");
        }
        if (std::any_of(value.cbegin(), value.cend(),
                        [](const QChar character) { return character.category() == QChar::Other_Control; }))
        {
            return refuse("session.activity text must be plain text");
        }
        parsed.text = value.toStdString();
    }

    if (const auto outcome = message.fields.find(QStringLiteral("outcome")); outcome != message.fields.end())
    {
        if (!outcome->isString())
        {
            return refuse("session.activity outcome must be a string");
        }
        parsed.outcome = outcome->toString().toStdString();
    }
    if (parsed.running && !parsed.outcome.empty())
    {
        return refuse("session.activity states an outcome only once a run is not running");
    }
    if (!parsed.running && parsed.outcome != "succeeded" && parsed.outcome != "failed" && parsed.outcome != "cancelled")
    {
        return refuse("session.activity outcome must be succeeded, failed or cancelled");
    }

    if (out_message)
    {
        *out_message = std::move(parsed);
    }
    return true;
}

bool windowRaiseFromProtocolMessage(const ExtensionProtocolMessage& message, WindowRaiseMessage* out_message,
                                    std::string* error)
{
    if (!parseRuntimeMessageType(message, "window.raise", error))
    {
        return false;
    }
    if (out_message)
    {
        out_message->session_id = message.session_id;
        out_message->request_id = message.request_id;
    }
    return true;
}

ExtensionProtocolMessage toProtocolMessage(const PanelDescribeMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "ui.describe";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("params")] = message.params;
    return protocol;
}

ExtensionProtocolMessage toProtocolMessage(const PanelPatchMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "ui.patch";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("action")] = QString::fromStdString(message.action_id);
    protocol.fields[QStringLiteral("values")] = message.values;
    if (!message.error.empty())
    {
        protocol.fields[QStringLiteral("error")] = QString::fromStdString(message.error);
    }
    return protocol;
}

bool panelDescribeFromProtocolMessage(const ExtensionProtocolMessage& message, PanelDescribeMessage* out_message,
                                      std::string* error)
{
    const auto refuse = [error](const char* reason) {
        if (error)
        {
            *error = reason;
        }
        return false;
    };
    if (!parseRuntimeMessageType(message, "ui.describe", error))
    {
        return false;
    }
    const auto params = message.fields.find(QStringLiteral("params"));
    if (params == message.fields.end() || !params->isArray())
    {
        return refuse("ui.describe requires an array field: params");
    }
    const QCborArray entries = params->toArray();
    if (static_cast<std::size_t>(entries.size()) > kPanelDescribeEntryLimit)
    {
        return refuse("ui.describe states more parameters than its limit");
    }
    if (std::any_of(entries.cbegin(), entries.cend(), [](const QCborValue& entry) { return !entry.isMap(); }))
    {
        return refuse("ui.describe params must each be a map");
    }
    if (out_message)
    {
        out_message->session_id = message.session_id;
        out_message->request_id = message.request_id;
        out_message->params = entries;
    }
    return true;
}

bool panelPatchFromProtocolMessage(const ExtensionProtocolMessage& message, PanelPatchMessage* out_message,
                                   std::string* error)
{
    const auto refuse = [error](const char* reason) {
        if (error)
        {
            *error = reason;
        }
        return false;
    };
    if (!parseRuntimeMessageType(message, "ui.patch", error))
    {
        return false;
    }
    const auto action = message.fields.find(QStringLiteral("action"));
    if (action == message.fields.end() || !action->isString() || action->toString().isEmpty())
    {
        return refuse("ui.patch requires a string field that is not empty: action");
    }
    const auto values = message.fields.find(QStringLiteral("values"));
    if (values == message.fields.end() || !values->isMap())
    {
        return refuse("ui.patch requires a map field: values");
    }
    PanelPatchMessage parsed;
    if (const auto failure = message.fields.find(QStringLiteral("error")); failure != message.fields.end())
    {
        if (!failure->isString())
        {
            return refuse("ui.patch error must be a string");
        }
        const QString text = failure->toString();
        if (static_cast<std::size_t>(text.size()) > kPanelPatchErrorLimit)
        {
            return refuse("ui.patch error is longer than its limit");
        }
        if (std::any_of(text.cbegin(), text.cend(), [](const QChar character) {
                return character.category() == QChar::Other_Control && character != QLatin1Char('\n');
            }))
        {
            return refuse("ui.patch error must be plain text");
        }
        parsed.error = text.toStdString();
    }
    if (out_message)
    {
        parsed.session_id = message.session_id;
        parsed.request_id = message.request_id;
        parsed.action_id = action->toString().toStdString();
        parsed.values = values->toMap();
        *out_message = std::move(parsed);
    }
    return true;
}

ExtensionProtocolMessage toProtocolMessage(const PanelHideMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "ui.hide";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    return protocol;
}

bool panelHideFromProtocolMessage(const ExtensionProtocolMessage& message, PanelHideMessage* out_message,
                                  std::string* error)
{
    if (!parseRuntimeMessageType(message, "ui.hide", error))
    {
        return false;
    }
    if (out_message)
    {
        out_message->session_id = message.session_id;
        out_message->request_id = message.request_id;
    }
    return true;
}

namespace
{

/// The fields an entry of a list of contributed processes may state, and where each is held.
struct ContributedProcessField
{
    const char* name;
    std::string ContributedProcessEntry::* member;
};

constexpr std::array<ContributedProcessField, 6> kContributedProcessFields = {{
    {"id_suffix", &ContributedProcessEntry::id_suffix},
    {"display_name", &ContributedProcessEntry::display_name},
    {"group", &ContributedProcessEntry::group},
    {"category", &ContributedProcessEntry::category},
    {"summary", &ContributedProcessEntry::summary},
    {"host_process", &ContributedProcessEntry::host_process},
}};

/// A name a manifest's process may have: letters, digits, `_` and `.`, and no `..`.
[[nodiscard]] bool isSafeIdentifier(const std::string& value)
{
    return !value.empty() && value.find("..") == std::string::npos &&
           std::all_of(value.begin(), value.end(), [](const char character) {
               return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                      (character >= '0' && character <= '9') || character == '_' || character == '.';
           });
}

/// Text a person reads as it is: no control character, not even a line break.
[[nodiscard]] bool isPlainText(const QString& value)
{
    return std::none_of(value.cbegin(), value.cend(),
                        [](const QChar character) { return character.category() == QChar::Other_Control; });
}

/// What a refusal quotes of a value an entry stated: no more than a name's length of it.
[[nodiscard]] std::string quotedValue(const std::string& value)
{
    return "'" +
           QString::fromStdString(value).left(static_cast<qsizetype>(kContributedProcessNameLimit)).toStdString() + "'";
}

} // namespace

ExtensionProtocolMessage toProtocolMessage(const ProcessesContributeMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "processes.contribute";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("entries")] = contributedProcessEntriesToCbor(message.entries);
    return protocol;
}

bool processesContributeFromProtocolMessage(const ExtensionProtocolMessage& message,
                                            ProcessesContributeMessage* out_message, std::string* error)
{
    if (!parseRuntimeMessageType(message, "processes.contribute", error))
    {
        return false;
    }
    if (message.request_id.empty())
    {
        if (error)
        {
            *error = "processes.contribute requires a request_id";
        }
        return false;
    }
    const auto entries = message.fields.find(QStringLiteral("entries"));
    if (entries == message.fields.end())
    {
        if (error)
        {
            *error = "processes.contribute requires an array field: entries";
        }
        return false;
    }
    ProcessesContributeMessage parsed;
    if (!contributedProcessEntriesFromCbor(entries.value(), &parsed.entries, error))
    {
        return false;
    }
    if (out_message)
    {
        parsed.session_id = message.session_id;
        parsed.request_id = message.request_id;
        *out_message = std::move(parsed);
    }
    return true;
}

QCborArray contributedProcessEntriesToCbor(const std::vector<ContributedProcessEntry>& entries)
{
    QCborArray array;
    for (const ContributedProcessEntry& entry : entries)
    {
        QCborMap map;
        for (const ContributedProcessField& field : kContributedProcessFields)
        {
            const std::string& value = entry.*field.member;
            if (!value.empty())
            {
                map[QString::fromLatin1(field.name)] = QString::fromStdString(value);
            }
        }
        array.push_back(map);
    }
    return array;
}

bool contributedProcessEntriesFromCbor(const QCborValue& value, std::vector<ContributedProcessEntry>* out_entries,
                                       std::string* error)
{
    const auto refuse = [error](std::string reason) {
        if (error)
        {
            *error = std::move(reason);
        }
        return false;
    };
    if (!value.isArray())
    {
        return refuse("the contributed processes must be an array");
    }
    const QCborArray array = value.toArray();
    if (static_cast<std::size_t>(array.size()) > kContributedProcessLimit)
    {
        return refuse(fmt::format("the list holds {} entries, more than its limit of {}", array.size(),
                                  kContributedProcessLimit));
    }

    std::vector<ContributedProcessEntry> entries;
    entries.reserve(static_cast<std::size_t>(array.size()));
    for (qsizetype index = 0; index < array.size(); ++index)
    {
        const std::string where = fmt::format("entry {}", index + 1);
        const QCborValue item = array.at(index);
        if (!item.isMap())
        {
            return refuse(where + " is not a map");
        }
        const QCborMap map = item.toMap();
        for (auto it = map.constBegin(); it != map.constEnd(); ++it)
        {
            const QString key = it.key().isString() ? it.key().toString() : QString();
            const bool known =
                std::any_of(kContributedProcessFields.begin(), kContributedProcessFields.end(),
                            [&key](const ContributedProcessField& field) { return key == QLatin1String(field.name); });
            if (!known)
            {
                return refuse(where + " states a field a contributed process has not: " +
                              (key.isEmpty() ? std::string("(not a name)") : key.toStdString()));
            }
            if (!it.value().isString())
            {
                return refuse(where + "'s " + key.toStdString() + " is not a string");
            }
        }

        const auto text = [&map](const char* name) { return map.value(QLatin1String(name)).toString(); };
        ContributedProcessEntry entry;
        // An identifier is bounded as a name is: it becomes a process's id, an action's name and a settings key.
        for (const char* identifier : {"id_suffix", "category", "host_process"})
        {
            const QString stated = text(identifier);
            if (static_cast<std::size_t>(stated.size()) > kContributedProcessIdentifierLimit)
            {
                return refuse(fmt::format("{}'s {} is {} characters long, longer than its limit of {}", where,
                                          identifier, stated.size(), kContributedProcessIdentifierLimit));
            }
        }
        entry.id_suffix = text("id_suffix").toStdString();
        if (!isSafeIdentifier(entry.id_suffix))
        {
            return refuse(where + "'s id_suffix " + quotedValue(entry.id_suffix) + " is not a safe identifier");
        }
        const std::string named = where + " (" + quotedValue(entry.id_suffix) + ")";
        if (std::any_of(entries.begin(), entries.end(), [&entry](const ContributedProcessEntry& earlier) {
                return earlier.id_suffix == entry.id_suffix;
            }))
        {
            return refuse(named + " states an id_suffix an earlier entry stated");
        }

        struct Bounded
        {
            const char* name;
            std::size_t limit;
            std::string ContributedProcessEntry::* member;
        };
        for (const Bounded& bounded :
             {Bounded{"display_name", kContributedProcessNameLimit, &ContributedProcessEntry::display_name},
              Bounded{"group", kContributedProcessGroupLimit, &ContributedProcessEntry::group},
              Bounded{"summary", kContributedProcessSummaryLimit, &ContributedProcessEntry::summary}})
        {
            const QString stated = text(bounded.name);
            if (static_cast<std::size_t>(stated.size()) > bounded.limit)
            {
                return refuse(fmt::format("{}'s {} is {} characters long, longer than its limit of {}", named,
                                          bounded.name, stated.size(), bounded.limit));
            }
            if (!isPlainText(stated))
            {
                return refuse(named + "'s " + bounded.name + " is not plain text");
            }
            entry.*bounded.member = stated.toStdString();
        }
        if (entry.display_name.empty())
        {
            return refuse(named + " states no display_name");
        }

        for (const char* identifier : {"category", "host_process"})
        {
            const std::string stated = text(identifier).toStdString();
            if (map.contains(QLatin1String(identifier)) && !isSafeIdentifier(stated))
            {
                return refuse(named + "'s " + identifier + " " + quotedValue(stated) + " is not a safe identifier");
            }
        }
        entry.category = text("category").toStdString();
        entry.host_process = text("host_process").toStdString();
        entries.push_back(std::move(entry));
    }

    if (out_entries)
    {
        *out_entries = std::move(entries);
    }
    return true;
}

namespace
{

/// A refusal of a request, saying what was wrong.
[[nodiscard]] bool refuseRequest(std::string* error, std::string reason)
{
    if (error)
    {
        *error = std::move(reason);
    }
    return false;
}

/// Whether a request names only the fields it may: the first it names that it may not, or none.
[[nodiscard]] std::optional<std::string> fieldNotStated(const QCborMap& fields,
                                                        const std::initializer_list<const char*> allowed)
{
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it)
    {
        const QString key = it.key().isString() ? it.key().toString() : QString();
        const bool known = std::any_of(allowed.begin(), allowed.end(),
                                       [&key](const char* name) { return key == QLatin1String(name); });
        if (!known)
        {
            return key.isEmpty() ? std::string("(not a name)") : key.toStdString();
        }
    }
    return std::nullopt;
}

/// A finite number of a CBOR value: an integer or a floating-point number.
[[nodiscard]] std::optional<double> finiteNumber(const QCborValue& value)
{
    if (value.isInteger())
    {
        return static_cast<double>(value.toInteger());
    }
    if (value.isDouble() && std::isfinite(value.toDouble()))
    {
        return value.toDouble();
    }
    return std::nullopt;
}

/// A colour written `#rrggbb` (opaque) or `#rrggbbaa`, as 0xAARRGGBB.
[[nodiscard]] std::optional<std::uint32_t> colorFromText(const QString& text)
{
    if (!text.startsWith(QLatin1Char('#')) || (text.size() != 7 && text.size() != 9) ||
        !std::all_of(text.cbegin() + 1, text.cend(), [](const QChar character) {
            const char16_t code = character.unicode();
            return (code >= u'0' && code <= u'9') || (code >= u'a' && code <= u'f') || (code >= u'A' && code <= u'F');
        }))
    {
        return std::nullopt;
    }
    bool parsed = false;
    const std::uint32_t value = text.mid(1).toUInt(&parsed, 16);
    if (!parsed)
    {
        return std::nullopt;
    }
    return text.size() == 7 ? (0xFF000000u | value) : (((value & 0xFFu) << 24u) | (value >> 8u));
}

/// A colour as 0xAARRGGBB, written `#rrggbbaa`.
[[nodiscard]] QString colorToText(const std::uint32_t color)
{
    return QString::fromStdString(fmt::format("#{:06x}{:02x}", color & 0x00FFFFFFu, color >> 24u));
}

/// A name a display mode is reported under: letters, digits and `_`.
[[nodiscard]] bool isModeName(const std::string& value)
{
    return !value.empty() && value.size() <= 64u && std::all_of(value.begin(), value.end(), [](const char character) {
        return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
               (character >= '0' && character <= '9') || character == '_';
    });
}

/// Reads one shape of a `view.overlay`'s `add`, refused at its first error; `where` names it in the refusal.
[[nodiscard]] bool viewOverlayShapeFromCbor(const QCborValue& value, const std::string& where,
                                            ViewOverlayShape* out_shape, std::string* error)
{
    if (!value.isMap())
    {
        return refuseRequest(error, where + " is not a map");
    }
    const QCborMap map = value.toMap();
    if (const auto stray = fieldNotStated(map, {"kind", "points", "color", "filled", "label"}))
    {
        return refuseRequest(error, where + " states a field a shape has not: " + *stray);
    }

    ViewOverlayShape shape;
    const QCborValue kind = map.value(QStringLiteral("kind"));
    if (!kind.isString() || (kind.toString() != QLatin1String("polygon") && kind.toString() != QLatin1String("line")))
    {
        return refuseRequest(error, where + "'s kind is neither 'polygon' nor 'line'");
    }
    shape.closed = kind.toString() == QLatin1String("polygon");

    const QCborValue points = map.value(QStringLiteral("points"));
    if (!points.isArray())
    {
        return refuseRequest(error, where + "'s points are not an array");
    }
    const QCborArray coordinates = points.toArray();
    if (coordinates.isEmpty() || coordinates.size() % 2 != 0)
    {
        return refuseRequest(error, where + "'s points are not pairs of an x and a y, at least one");
    }
    shape.points.reserve(static_cast<std::size_t>(coordinates.size() / 2));
    for (qsizetype index = 0; index < coordinates.size(); index += 2)
    {
        const std::optional<double> x = finiteNumber(coordinates.at(index));
        const std::optional<double> y = finiteNumber(coordinates.at(index + 1));
        if (!x.has_value() || !y.has_value())
        {
            return refuseRequest(error, fmt::format("{}'s point {} is not finite", where, index / 2 + 1));
        }
        shape.points.push_back(ViewOverlayPoint{*x, *y});
    }

    const QCborValue color = map.value(QStringLiteral("color"));
    const std::optional<std::uint32_t> parsed_color =
        color.isString() ? colorFromText(color.toString()) : std::optional<std::uint32_t>();
    if (!parsed_color.has_value())
    {
        return refuseRequest(error, where + "'s color is not written '#rrggbb' or '#rrggbbaa'");
    }
    shape.color = *parsed_color;

    if (map.contains(QStringLiteral("filled")))
    {
        const QCborValue filled = map.value(QStringLiteral("filled"));
        if (!filled.isBool())
        {
            return refuseRequest(error, where + "'s filled is not a bool");
        }
        if (filled.toBool() && !shape.closed)
        {
            return refuseRequest(error, where + " is a line, which is never filled");
        }
        shape.filled = filled.toBool();
    }

    if (map.contains(QStringLiteral("label")))
    {
        const QCborValue label = map.value(QStringLiteral("label"));
        if (!label.isString())
        {
            return refuseRequest(error, where + "'s label is not a string");
        }
        const QString text = label.toString();
        if (static_cast<std::size_t>(text.size()) > kViewOverlayLabelLimit)
        {
            return refuseRequest(error, fmt::format("{}'s label is {} characters long, longer than its limit of {}",
                                                    where, text.size(), kViewOverlayLabelLimit));
        }
        if (!isPlainText(text))
        {
            return refuseRequest(error, where + "'s label is not plain text");
        }
        shape.label = text.toStdString();
    }

    if (out_shape)
    {
        *out_shape = std::move(shape);
    }
    return true;
}

/// Reads what every request of a view checks first: its type and session, and a request id.
[[nodiscard]] bool viewRequestHead(const ExtensionProtocolMessage& message, const std::string_view type,
                                   std::string* error)
{
    if (!parseRuntimeMessageType(message, type, error))
    {
        return false;
    }
    if (message.request_id.empty())
    {
        return refuseRequest(error, std::string(type) + " requires a request_id");
    }
    return true;
}

} // namespace

ExtensionProtocolMessage toProtocolMessage(const ViewOverlayMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.overlay";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    if (message.clear)
    {
        protocol.fields[QStringLiteral("clear")] = true;
    }
    if (!message.remove.empty())
    {
        QCborArray remove;
        for (const std::int64_t id : message.remove)
        {
            remove.push_back(static_cast<qint64>(id));
        }
        protocol.fields[QStringLiteral("remove")] = remove;
    }
    if (!message.add.empty())
    {
        QCborArray add;
        for (const ViewOverlayShape& shape : message.add)
        {
            QCborArray points;
            for (const ViewOverlayPoint& point : shape.points)
            {
                points.push_back(point.x);
                points.push_back(point.y);
            }
            QCborMap map{{QStringLiteral("kind"), shape.closed ? QStringLiteral("polygon") : QStringLiteral("line")},
                         {QStringLiteral("points"), points},
                         {QStringLiteral("color"), colorToText(shape.color)}};
            if (shape.filled)
            {
                map[QStringLiteral("filled")] = true;
            }
            if (!shape.label.empty())
            {
                map[QStringLiteral("label")] = QString::fromStdString(shape.label);
            }
            add.push_back(map);
        }
        protocol.fields[QStringLiteral("add")] = add;
    }
    return protocol;
}

bool viewOverlayFromProtocolMessage(const ExtensionProtocolMessage& message, ViewOverlayMessage* out_message,
                                    std::string* error)
{
    if (!viewRequestHead(message, "view.overlay", error))
    {
        return false;
    }
    if (const auto stray = fieldNotStated(message.fields, {"clear", "remove", "add"}))
    {
        return refuseRequest(error, "view.overlay states a field it has not: " + *stray);
    }

    ViewOverlayMessage parsed;
    if (message.fields.contains(QStringLiteral("clear")))
    {
        const QCborValue clear = message.fields.value(QStringLiteral("clear"));
        if (!clear.isBool())
        {
            return refuseRequest(error, "view.overlay's clear is not a bool");
        }
        parsed.clear = clear.toBool();
    }

    if (message.fields.contains(QStringLiteral("remove")))
    {
        const QCborValue remove = message.fields.value(QStringLiteral("remove"));
        if (!remove.isArray())
        {
            return refuseRequest(error, "view.overlay's remove is not an array");
        }
        const QCborArray ids = remove.toArray();
        if (static_cast<std::size_t>(ids.size()) > kViewOverlayShapeLimit)
        {
            return refuseRequest(error, fmt::format("view.overlay removes {} shapes, more than a session may keep ({})",
                                                    ids.size(), kViewOverlayShapeLimit));
        }
        for (qsizetype index = 0; index < ids.size(); ++index)
        {
            const QCborValue id = ids.at(index);
            if (!id.isInteger() || id.toInteger() <= 0)
            {
                return refuseRequest(error, fmt::format("view.overlay's remove {} is not a shape's id", index + 1));
            }
            if (std::find(parsed.remove.begin(), parsed.remove.end(), id.toInteger()) != parsed.remove.end())
            {
                return refuseRequest(error, fmt::format("view.overlay removes shape {} twice", id.toInteger()));
            }
            parsed.remove.push_back(id.toInteger());
        }
        if (parsed.clear && !parsed.remove.empty())
        {
            return refuseRequest(error, "view.overlay clears every shape and names shapes to remove");
        }
    }

    if (message.fields.contains(QStringLiteral("add")))
    {
        const QCborValue add = message.fields.value(QStringLiteral("add"));
        if (!add.isArray())
        {
            return refuseRequest(error, "view.overlay's add is not an array");
        }
        const QCborArray shapes = add.toArray();
        if (static_cast<std::size_t>(shapes.size()) > kViewOverlayShapeLimit)
        {
            return refuseRequest(error, fmt::format("view.overlay adds {} shapes, more than a session may keep ({})",
                                                    shapes.size(), kViewOverlayShapeLimit));
        }
        std::size_t points = 0u;
        parsed.add.reserve(static_cast<std::size_t>(shapes.size()));
        for (qsizetype index = 0; index < shapes.size(); ++index)
        {
            // The points are counted before a shape is read, so a request far over the limit is refused unread.
            const QCborValue stated = shapes.at(index).toMap().value(QStringLiteral("points"));
            points += stated.isArray() ? static_cast<std::size_t>(stated.toArray().size() / 2) : 0u;
            if (points > kViewOverlayPointLimit)
            {
                return refuseRequest(error, fmt::format("view.overlay adds more than {} points, the most a session's "
                                                        "shapes may hold together",
                                                        kViewOverlayPointLimit));
            }
            ViewOverlayShape shape;
            if (!viewOverlayShapeFromCbor(shapes.at(index), fmt::format("shape {}", index + 1), &shape, error))
            {
                return false;
            }
            parsed.add.push_back(std::move(shape));
        }
    }

    if (out_message)
    {
        parsed.session_id = message.session_id;
        parsed.request_id = message.request_id;
        *out_message = std::move(parsed);
    }
    return true;
}

ExtensionProtocolMessage toProtocolMessage(const ViewSelectionMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.selection";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("enabled")] = message.enabled;
    if (message.rect.has_value())
    {
        protocol.fields[QStringLiteral("rect")] =
            QCborArray{message.rect->x, message.rect->y, message.rect->width, message.rect->height};
    }
    return protocol;
}

bool viewSelectionFromProtocolMessage(const ExtensionProtocolMessage& message, ViewSelectionMessage* out_message,
                                      std::string* error)
{
    if (!viewRequestHead(message, "view.selection", error))
    {
        return false;
    }
    if (const auto stray = fieldNotStated(message.fields, {"enabled", "rect"}))
    {
        return refuseRequest(error, "view.selection states a field it has not: " + *stray);
    }
    const QCborValue enabled = message.fields.value(QStringLiteral("enabled"));
    if (!enabled.isBool())
    {
        return refuseRequest(error, "view.selection's enabled is not a bool");
    }

    ViewSelectionMessage parsed;
    parsed.enabled = enabled.toBool();
    if (message.fields.contains(QStringLiteral("rect")))
    {
        if (!parsed.enabled)
        {
            return refuseRequest(error, "view.selection states a rectangle for an area it turns off");
        }
        const QCborValue rect = message.fields.value(QStringLiteral("rect"));
        const QCborArray sides = rect.isArray() ? rect.toArray() : QCborArray();
        const bool integers = sides.size() == 4 && std::all_of(sides.begin(), sides.end(), [](const QCborValue& side) {
                                  return side.isInteger() && side.toInteger() >= std::numeric_limits<int>::min() &&
                                         side.toInteger() <= std::numeric_limits<int>::max();
                              });
        if (!integers)
        {
            return refuseRequest(error, "view.selection's rect is not four integers: x, y, width, height");
        }
        ViewSelectionRect read{static_cast<int>(sides.at(0).toInteger()), static_cast<int>(sides.at(1).toInteger()),
                               static_cast<int>(sides.at(2).toInteger()), static_cast<int>(sides.at(3).toInteger())};
        if (read.width <= 0 || read.height <= 0)
        {
            return refuseRequest(error, "view.selection's rect has a side that is not positive");
        }
        parsed.rect = read;
    }

    if (out_message)
    {
        parsed.session_id = message.session_id;
        parsed.request_id = message.request_id;
        *out_message = std::move(parsed);
    }
    return true;
}

ExtensionProtocolMessage toProtocolMessage(const ViewDisplayMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.display";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    if (message.zoom_percent.has_value())
    {
        protocol.fields[QStringLiteral("zoom")] = *message.zoom_percent;
    }
    if (message.center.has_value())
    {
        protocol.fields[QStringLiteral("center")] = QCborArray{message.center->x, message.center->y};
    }
    if (message.fit)
    {
        protocol.fields[QStringLiteral("fit")] = true;
    }
    if (!message.mode.empty())
    {
        protocol.fields[QStringLiteral("mode")] = QString::fromStdString(message.mode);
    }
    return protocol;
}

bool viewDisplayFromProtocolMessage(const ExtensionProtocolMessage& message, ViewDisplayMessage* out_message,
                                    std::string* error)
{
    if (!viewRequestHead(message, "view.display", error))
    {
        return false;
    }
    if (const auto stray = fieldNotStated(message.fields, {"zoom", "center", "fit", "mode"}))
    {
        return refuseRequest(error, "view.display states a field it has not: " + *stray);
    }

    ViewDisplayMessage parsed;
    if (message.fields.contains(QStringLiteral("zoom")))
    {
        const std::optional<double> zoom = finiteNumber(message.fields.value(QStringLiteral("zoom")));
        if (!zoom.has_value() || *zoom <= 0.0)
        {
            return refuseRequest(error, "view.display's zoom is not a finite positive number");
        }
        parsed.zoom_percent = *zoom;
    }
    if (message.fields.contains(QStringLiteral("center")))
    {
        const QCborValue center = message.fields.value(QStringLiteral("center"));
        const QCborArray coordinates = center.isArray() ? center.toArray() : QCborArray();
        const std::optional<double> x = coordinates.size() == 2 ? finiteNumber(coordinates.at(0)) : std::nullopt;
        const std::optional<double> y = coordinates.size() == 2 ? finiteNumber(coordinates.at(1)) : std::nullopt;
        if (!x.has_value() || !y.has_value())
        {
            return refuseRequest(error, "view.display's center is not two finite numbers");
        }
        parsed.center = ViewOverlayPoint{*x, *y};
    }
    if (message.fields.contains(QStringLiteral("fit")))
    {
        const QCborValue fit = message.fields.value(QStringLiteral("fit"));
        if (!fit.isBool())
        {
            return refuseRequest(error, "view.display's fit is not a bool");
        }
        parsed.fit = fit.toBool();
    }
    if (parsed.fit && (parsed.zoom_percent.has_value() || parsed.center.has_value()))
    {
        return refuseRequest(error, "view.display states fit to window with a zoom or a centre, which it sets itself");
    }
    if (message.fields.contains(QStringLiteral("mode")))
    {
        const QCborValue mode = message.fields.value(QStringLiteral("mode"));
        if (!mode.isString() || !isModeName(mode.toString().toStdString()))
        {
            return refuseRequest(error, "view.display's mode is not a display mode's name");
        }
        parsed.mode = mode.toString().toStdString();
    }
    if (!parsed.zoom_percent.has_value() && !parsed.center.has_value() && !parsed.fit && parsed.mode.empty())
    {
        return refuseRequest(error, "view.display states none of a zoom, a centre, fit to window and a mode");
    }

    if (out_message)
    {
        parsed.session_id = message.session_id;
        parsed.request_id = message.request_id;
        *out_message = std::move(parsed);
    }
    return true;
}

ExtensionProtocolMessage toProtocolMessage(const ViewHistoryMessage& message)
{
    ExtensionProtocolMessage protocol;
    protocol.type = "view.history";
    protocol.session_id = message.session_id;
    protocol.request_id = message.request_id;
    protocol.fields[QStringLiteral("action")] =
        message.action == ViewHistoryAction::Undo ? QStringLiteral("undo") : QStringLiteral("redo");
    return protocol;
}

bool viewHistoryFromProtocolMessage(const ExtensionProtocolMessage& message, ViewHistoryMessage* out_message,
                                    std::string* error)
{
    if (!viewRequestHead(message, "view.history", error))
    {
        return false;
    }
    if (const auto stray = fieldNotStated(message.fields, {"action"}))
    {
        return refuseRequest(error, "view.history states a field it has not: " + *stray);
    }
    const QCborValue action = message.fields.value(QStringLiteral("action"));
    if (!action.isString() ||
        (action.toString() != QLatin1String("undo") && action.toString() != QLatin1String("redo")))
    {
        return refuseRequest(error, "view.history's action is neither 'undo' nor 'redo'");
    }

    if (out_message)
    {
        ViewHistoryMessage parsed;
        parsed.session_id = message.session_id;
        parsed.request_id = message.request_id;
        parsed.action = action.toString() == QLatin1String("undo") ? ViewHistoryAction::Undo : ViewHistoryAction::Redo;
        *out_message = std::move(parsed);
    }
    return true;
}

std::string_view viewRequestCapability(const std::string_view message_type)
{
    if (message_type == "view.overlay")
    {
        return kViewOverlayCapability;
    }
    if (message_type == "view.selection")
    {
        return kViewSelectionCapability;
    }
    if (message_type == "view.display")
    {
        return kViewDisplayCapability;
    }
    if (message_type == "view.history")
    {
        return kViewHistoryCapability;
    }
    return {};
}

bool servesHostedPanel(const RuntimeHelloAckMessage& ack)
{
    return std::find(ack.capabilities.begin(), ack.capabilities.end(), kHostedPanelCapability) !=
           ack.capabilities.end();
}

bool hostedPanelEventFrom(const ExtensionProtocolMessage& message, HostedPanelEvent* event, std::string* error)
{
    const auto refuse = [error](const char* reason) {
        if (error)
        {
            *error = reason;
        }
        return false;
    };
    UiEventMessage told;
    if (!uiEventFromProtocolMessage(message, &told, error))
    {
        return false;
    }
    if (!told.value.isMap())
    {
        return refuse("a hosted panel's ui.event carries a map");
    }
    const QCborMap value = told.value.toMap();
    HostedPanelEvent read;
    if (told.event_name == "parameters_changed")
    {
        read.kind = HostedPanelEvent::Kind::ParametersChanged;
        const QCborValue params = value.value(QStringLiteral("params"));
        const QCborValue changed = value.value(QStringLiteral("changed"));
        const QCborValue reason = value.value(QStringLiteral("reason"));
        if (!params.isMap() || !changed.isArray() || !reason.isString())
        {
            return refuse("parameters_changed states its params, the keys that changed and why");
        }
        read.params = params.toMap();
        for (const QCborValue& key : changed.toArray())
        {
            if (!key.isString())
            {
                return refuse("parameters_changed names its keys as strings");
            }
            read.changedKeys.push_back(key.toString());
        }
        read.reason = reason.toString();
    }
    else if (told.event_name == "clicked")
    {
        read.kind = HostedPanelEvent::Kind::Action;
        const QCborValue params = value.value(QStringLiteral("params"));
        if (told.widget_id.empty() || !params.isMap())
        {
            return refuse("clicked names its action and states the params");
        }
        read.actionId = told.widget_id;
        read.params = params.toMap();
    }
    else if (told.event_name == "tool_record")
    {
        read.kind = HostedPanelEvent::Kind::ToolRecord;
        read.toolRecord = value;
    }
    else
    {
        return refuse("a hosted panel's ui.event is parameters_changed, clicked or tool_record");
    }
    if (event)
    {
        *event = std::move(read);
    }
    return true;
}

ExtensionProtocolMessage hostedPanelDescription(const std::string& sessionId, const QJsonArray& params)
{
    PanelDescribeMessage described;
    described.session_id = sessionId;
    described.params = QCborArray::fromJsonArray(params);
    return toProtocolMessage(described);
}

ExtensionProtocolMessage hostedActionAnswer(const std::string& sessionId, const std::string& actionId,
                                            const QCborMap& values, const std::string& error)
{
    PanelPatchMessage patch;
    patch.session_id = sessionId;
    patch.action_id = actionId;
    if (error.empty())
    {
        patch.values = values;
    }
    else
    {
        // What the application reads is plain text of a bound: a line break stays, any other control goes.
        QString text = QString::fromStdString(error).left(static_cast<qsizetype>(kPanelPatchErrorLimit));
        text.erase(std::remove_if(text.begin(), text.end(),
                                  [](const QChar character) {
                                      return character.category() == QChar::Other_Control &&
                                             character != QLatin1Char('\n');
                                  }),
                   text.end());
        patch.error = text.isEmpty() ? std::string("The action failed") : text.toStdString();
    }
    return toProtocolMessage(patch);
}

const SharedBufferDescriptor* lentOutputOf(const std::string_view requestKind,
                                           const std::vector<SharedBufferDescriptor>& buffers)
{
    const SharedBufferRole role = requestKind == "preview" ? SharedBufferRole::Preview : SharedBufferRole::Destination;
    const auto lent = std::find_if(buffers.begin(), buffers.end(), [role](const SharedBufferDescriptor& buffer) {
        return buffer.buffer_role == role && buffer.access_mode == SharedBufferAccessMode::ReadWrite;
    });
    return lent != buffers.end() ? &*lent : nullptr;
}

QCborMap sharedBufferDescriptorToCborMap(const SharedBufferDescriptor& descriptor)
{
    QCborMap map;
    map[QStringLiteral("buffer_id")] = QString::fromStdString(descriptor.buffer_id);
    if (!descriptor.symbolic_name.empty())
    {
        map[QStringLiteral("symbolic_name")] = QString::fromStdString(descriptor.symbolic_name);
    }
    if (!descriptor.mapping_name.empty())
    {
        map[QStringLiteral("mapping_name")] = QString::fromStdString(descriptor.mapping_name);
    }
    if (!descriptor.mapped_file_path.empty())
    {
        map[QStringLiteral("mapped_file_path")] = QString::fromStdString(descriptor.mapped_file_path);
    }
    map[QStringLiteral("byte_size")] = static_cast<qint64>(descriptor.byte_size);
    map[QStringLiteral("width")] = descriptor.width;
    map[QStringLiteral("height")] = descriptor.height;
    map[QStringLiteral("channels")] = descriptor.channels;
    map[QStringLiteral("pixel_type")] = QString::fromLatin1(sharedBufferPixelTypeName(descriptor.pixel_type).data());
    map[QStringLiteral("pixel_format")] =
        QString::fromLatin1(sharedBufferPixelFormatName(descriptor.pixel_format).data());
    map[QStringLiteral("color_space")] = QString::fromLatin1(sharedBufferColorSpaceName(descriptor.color_space).data());
    map[QStringLiteral("row_stride")] = static_cast<qint64>(descriptor.row_stride);
    map[QStringLiteral("plane_stride")] = static_cast<qint64>(descriptor.plane_stride);
    map[QStringLiteral("access_mode")] = QString::fromLatin1(sharedBufferAccessModeName(descriptor.access_mode).data());
    map[QStringLiteral("buffer_role")] = QString::fromLatin1(sharedBufferRoleName(descriptor.buffer_role).data());
    if (descriptor.offset_x.has_value())
    {
        map[QStringLiteral("offset_x")] = *descriptor.offset_x;
    }
    if (descriptor.offset_y.has_value())
    {
        map[QStringLiteral("offset_y")] = *descriptor.offset_y;
    }
    if (descriptor.source_width.has_value())
    {
        map[QStringLiteral("source_width")] = *descriptor.source_width;
    }
    if (descriptor.source_height.has_value())
    {
        map[QStringLiteral("source_height")] = *descriptor.source_height;
    }
    if (!descriptor.metadata_sidecar.empty())
    {
        map[QStringLiteral("metadata_sidecar")] = QString::fromStdString(descriptor.metadata_sidecar);
    }
    return map;
}

bool sharedBufferDescriptorFromCborValue(const QCborValue& value, SharedBufferDescriptor* out_descriptor,
                                         std::string* error)
{
    if (!value.isMap())
    {
        if (error)
        {
            *error = "Shared buffer descriptor must be a map";
        }
        return false;
    }

    const auto map = value.toMap();
    SharedBufferDescriptor descriptor;
    if (!requireString(map, "buffer_id", &descriptor.buffer_id, error) ||
        !requireUInt64(map, "byte_size", &descriptor.byte_size, error) ||
        !requireInt(map, "width", &descriptor.width, error) || !requireInt(map, "height", &descriptor.height, error) ||
        !requireInt(map, "channels", &descriptor.channels, error) ||
        !requireUInt64(map, "row_stride", &descriptor.row_stride, error) ||
        !requireUInt64(map, "plane_stride", &descriptor.plane_stride, error))
    {
        return false;
    }

    const auto optional_string = [&map](const char* key, std::string* out_value, std::string* out_error) -> bool {
        const auto it = map.find(QString::fromLatin1(key));
        if (it == map.end())
        {
            if (out_value)
            {
                out_value->clear();
            }
            return true;
        }
        if (!it->isString())
        {
            if (out_error)
            {
                *out_error = std::string("Optional string field is invalid: ") + key;
            }
            return false;
        }
        if (out_value)
        {
            *out_value = it->toString().toStdString();
        }
        return true;
    };

    if (!optional_string("symbolic_name", &descriptor.symbolic_name, error) ||
        !optional_string("mapping_name", &descriptor.mapping_name, error) ||
        !optional_string("mapped_file_path", &descriptor.mapped_file_path, error) ||
        !optional_string("metadata_sidecar", &descriptor.metadata_sidecar, error) ||
        !readOptionalInt(map, "offset_x", &descriptor.offset_x, error) ||
        !readOptionalInt(map, "offset_y", &descriptor.offset_y, error) ||
        !readOptionalInt(map, "source_width", &descriptor.source_width, error) ||
        !readOptionalInt(map, "source_height", &descriptor.source_height, error))
    {
        return false;
    }

    std::string enum_value;
    if (!requireString(map, "pixel_type", &enum_value, error) ||
        !parseEnum(enum_value, kPixelTypes, &descriptor.pixel_type))
    {
        if (error && error->empty())
        {
            *error = "Unknown pixel_type value";
        }
        return false;
    }

    if (!requireString(map, "pixel_format", &enum_value, error) ||
        !parseEnum(enum_value, kPixelFormats, &descriptor.pixel_format))
    {
        if (error && error->empty())
        {
            *error = "Unknown pixel_format value";
        }
        return false;
    }

    if (!requireString(map, "color_space", &enum_value, error) ||
        !parseEnum(enum_value, kColorSpaces, &descriptor.color_space))
    {
        if (error && error->empty())
        {
            *error = "Unknown color_space value";
        }
        return false;
    }

    if (!requireString(map, "access_mode", &enum_value, error) ||
        !parseEnum(enum_value, kAccessModes, &descriptor.access_mode))
    {
        if (error && error->empty())
        {
            *error = "Unknown access_mode value";
        }
        return false;
    }

    if (!requireString(map, "buffer_role", &enum_value, error) ||
        !parseEnum(enum_value, kBufferRoles, &descriptor.buffer_role))
    {
        if (error && error->empty())
        {
            *error = "Unknown buffer_role value";
        }
        return false;
    }

    const auto validation = validateSharedBufferDescriptor(descriptor);
    if (!validation.ok())
    {
        if (error)
        {
            *error = validation.error;
        }
        return false;
    }

    if (out_descriptor)
    {
        *out_descriptor = std::move(descriptor);
    }
    return true;
}

namespace
{

/// The product of two sizes, or none when it would leave 64 bits: a layout past them is no buffer's.
std::optional<std::uint64_t> productOf(const std::uint64_t a, const std::uint64_t b) noexcept
{
    if (a != 0u && b > std::numeric_limits<std::uint64_t>::max() / a)
    {
        return std::nullopt;
    }
    return a * b;
}

} // namespace

SharedBufferDescriptorValidation validateSharedBufferDescriptor(const SharedBufferDescriptor& descriptor)
{
    SharedBufferDescriptorValidation validation;
    if (descriptor.buffer_id.empty())
    {
        validation.error = "Shared buffer descriptor requires a buffer_id";
        return validation;
    }
    if (descriptor.width <= 0 || descriptor.height <= 0 || descriptor.channels <= 0)
    {
        validation.error = "Shared buffer descriptor dimensions must be positive";
        return validation;
    }
    if (!pixelFormatMatchesChannels(descriptor))
    {
        validation.error = "Shared buffer descriptor channel count does not match its declared pixel_format";
        return validation;
    }

    const int sample_bytes = bytesPerSample(descriptor.pixel_type);
    if (sample_bytes <= 0)
    {
        validation.error = "Shared buffer descriptor uses an unsupported pixel type";
        return validation;
    }

    // Each size is worked out in 64 bits and refused when it would leave them: a wrapped stride is a small number a
    // small buffer meets, under a width and a height a reader indexes far past it.
    const std::optional<std::uint64_t> expected_row_stride =
        productOf(static_cast<std::uint64_t>(descriptor.width), static_cast<std::uint64_t>(sample_bytes));
    const std::optional<std::uint64_t> expected_plane_stride =
        expected_row_stride.has_value() ? productOf(*expected_row_stride, static_cast<std::uint64_t>(descriptor.height))
                                        : std::nullopt;
    const std::optional<std::uint64_t> minimum_layout =
        expected_plane_stride.has_value()
            ? productOf(*expected_plane_stride, static_cast<std::uint64_t>(descriptor.channels))
            : std::nullopt;
    if (!minimum_layout.has_value())
    {
        validation.error = "Shared buffer descriptor declares a layout larger than 64 bits can address";
        return validation;
    }
    if (descriptor.row_stride != *expected_row_stride)
    {
        validation.error = "Shared buffer descriptor row_stride does not match the v1 planar contract";
        return validation;
    }

    if (descriptor.plane_stride != *expected_plane_stride)
    {
        validation.error = "Shared buffer descriptor plane_stride does not match the v1 planar contract";
        return validation;
    }

    const auto minimum_byte_size = *minimum_layout;
    if (descriptor.byte_size < minimum_byte_size)
    {
        validation.error = "Shared buffer descriptor byte_size is smaller than the declared image layout";
        return validation;
    }

    if (descriptor.offset_x.has_value() != descriptor.offset_y.has_value() ||
        descriptor.source_width.has_value() != descriptor.source_height.has_value())
    {
        validation.error = "Shared buffer descriptor sub-area fields must be provided as complete coordinate pairs";
        return validation;
    }

    if (descriptor.offset_x.has_value())
    {
        if (!descriptor.source_width.has_value() || !descriptor.source_height.has_value())
        {
            validation.error = "Shared buffer descriptor sub-area offsets require source dimensions";
            return validation;
        }
        if (*descriptor.offset_x < 0 || *descriptor.offset_y < 0 || *descriptor.source_width <= 0 ||
            *descriptor.source_height <= 0)
        {
            validation.error = "Shared buffer descriptor sub-area fields must be non-negative and bounded";
            return validation;
        }
        // The sums in 64 bits: an offset near an int's end and a width would pass its range.
        if (static_cast<std::int64_t>(*descriptor.offset_x) + descriptor.width > *descriptor.source_width ||
            static_cast<std::int64_t>(*descriptor.offset_y) + descriptor.height > *descriptor.source_height)
        {
            validation.error = "Shared buffer descriptor sub-area exceeds the declared source bounds";
            return validation;
        }
    }

    return validation;
}

} // namespace an::ui::extensions
