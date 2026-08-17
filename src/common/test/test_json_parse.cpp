/**
 * @file test_json_parse.cpp
 * @brief MQTT & BLE JSON parsing unit tests
 *
 * Tests the JSON parsing pipeline for both MQTT (AWS IoT) and BLE
 * communication paths to ensure no process crash under malformed input.
 *
 * Coverage:
 *   - Aws::Iot::JsonParse::ParseServiceMessageToCommandList (MQTT entry)
 *   - Protocol::ProtocolCovertJson (core protocol conversion)
 *   - Protocol::ProtocolCovert (integration: cmd dispatch + conversion)
 *
 * Build:
 *   ./mm -r -j -t
 *   or manually:
 *   cmake -DBUILD_TEST=ON ... && make iot_test_json_parse
 *
 * Run:
 *   ./out/<platform>/bin/iot_test_json_parse
 */

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <cstring>
#include <string>

// ── LOG stubs (avoid linking libmpc) ────────────────────────────
// Include the real ld_log.h first (it has #pragma once, so later
// includes are no-ops).  Then undef and replace with no-op stubs.

#include "ld_log.h"

#undef LOGD
#undef LOGI
#undef LOGW
#undef LOGE
#define LOGD(fmt, ...)
#define LOGI(fmt, ...)
#define LOGW(fmt, ...)
#define LOGE(fmt, ...)

// ── Protocol headers (the code under test) ──────────────────────

#include "platform_type.h"
#include "protocol_covert_json.h"
#include "protocol_covert.h"
#include "ld_ble_protocol.h"
#include "parse_message.h"

// Forward declare MachineInfo::dev_sn for PlatFormParam constructor
namespace MachineInfo { extern std::string dev_sn; }

// Provide PlatFormParam constructor definition (avoid linking platform_param.cpp)
// The class is declared in platform_param.h (included by parse_message.h)
Aws::Iot::PlatFormParam::PlatFormParam() {
    const std::string& sn = MachineInfo::dev_sn;
    service_topic_    = "$aws/things/" + sn + "/shadow/name/service/update";
    documents_topic_  = "$aws/things/" + sn + "/shadow/name/service/update/documents";
    property_topic_   = "$aws/things/" + sn + "/shadow/name/property/update";
    will_topic_ = reply_topic_ = property_topic_;
    will_topic_       = "$aws/things/" + sn + "/shadow/property/update";
}

using namespace Aws::Iot::JsonParse;
using namespace Protocol;
using namespace LDCtrlCmd;

// Set dev_sn for PlatFormParam::DocumentsTopic() to match test topics
namespace MachineInfo { std::string dev_sn = "25433HGU00030010"; }

// ═══════════════════════════════════════════════════════════════════
//  Phase 2: ParseServiceMessageToCommandList (MQTT entry point)
// ═══════════════════════════════════════════════════════════════════

class ParseServiceMessageTest : public ::testing::Test {
protected:
    std::string service_topic_ =
        "$aws/things/25433HGU00030010/shadow/name/service/update";
    std::string documents_topic_ =
        "$aws/things/25433HGU00030010/shadow/name/service/update/documents";
    std::string other_topic_ =
        "$aws/things/25433HGU00030010/shadow/name/unknown/update";
};

// ── Normal / valid inputs ───────────────────────────────────────

TEST_F(ParseServiceMessageTest, ServiceTopic_NormalCmd) {
    std::string msg = R"({
        "state": {
            "desired": {
                "cmd": "volume_ctl",
                "data": {"volume": 50}
            }
        }
    })";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, 0);
    EXPECT_TRUE(err.empty());
    ASSERT_EQ(cmds.size(), 1u);
    EXPECT_EQ(cmds[0].cmd, "volume_ctl");
}

TEST_F(ParseServiceMessageTest, ServiceTopic_MowStartCmd) {
    std::string msg = R"({
        "state": {
            "desired": {
                "cmd": "mow_start",
                "data": {}
            }
        }
    })";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, 0);
    ASSERT_EQ(cmds.size(), 1u);
    EXPECT_EQ(cmds[0].cmd, "mow_start");
}

TEST_F(ParseServiceMessageTest, DocumentsTopic_SilentOta) {
    std::string msg = R"({
        "previous": {
            "state": {
                "desired": {
                    "silent_ota": "https://example.com/fw.bin"
                }
            }
        }
    })";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(documents_topic_, msg);
    EXPECT_EQ(code, 0);
    ASSERT_EQ(cmds.size(), 1u);
    EXPECT_EQ(cmds[0].cmd, "silent_ota");
}

TEST_F(ParseServiceMessageTest, DocumentsTopic_CtlRtkBase) {
    std::string msg = R"({
        "previous": {
            "state": {
                "desired": {
                    "ctl_rtk_base": {"rtk_base_state": 2}
                }
            }
        }
    })";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(documents_topic_, msg);
    EXPECT_EQ(code, 0);
    ASSERT_EQ(cmds.size(), 1u);
    EXPECT_EQ(cmds[0].cmd, "ctl_rtk_base");
}

TEST_F(ParseServiceMessageTest, DocumentsTopic_BothSilentOtaAndRtk) {
    std::string msg = R"({
        "previous": {
            "state": {
                "desired": {
                    "silent_ota": "url",
                    "ctl_rtk_base": {"rtk_base_state": 1}
                }
            }
        }
    })";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(documents_topic_, msg);
    EXPECT_EQ(code, 0);
    EXPECT_EQ(cmds.size(), 2u);
}

TEST_F(ParseServiceMessageTest, ServiceTopic_ReqData_NoNeedHandle) {
    std::string msg = R"({
        "state": {
            "desired": {
                "req_data": 1
            }
        }
    })";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, 1);
}

TEST_F(ParseServiceMessageTest, ServiceTopic_ReportedOnly_NoNeedHandle) {
    std::string msg = R"({
        "state": {
            "reported": {
                "devStatus": "online"
            }
        }
    })";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, 1);
}

// ── Abnormal / crash-prone inputs ───────────────────────────────

TEST_F(ParseServiceMessageTest, EmptyString) {
    std::string msg;
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, GarbageBinaryData) {
    std::string msg = "\x01\x02\xFF\xFE\x00\xBD";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, TruncatedJson) {
    std::string msg = R"({"state":{"desired":{"cmd":"volume")";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, MissingDesiredKey) {
    std::string msg = R"({"state":{}})";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, CmdIsNotString) {
    std::string msg = R"({"state":{"desired":{"cmd":12345,"data":{}}}})";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, DesiredIsNull) {
    std::string msg = R"({"state":{"desired":null}})";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, StateIsNull) {
    std::string msg = R"({"state":null})";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, TopLevelIsNull) {
    std::string msg = "null";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, JsonArrayInsteadOfObject) {
    std::string msg = R"([1,2,3])";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, JsonNumber) {
    std::string msg = "42";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, JsonBoolean) {
    std::string msg = "true";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, ExtraDeeplyNestedJson) {
    // Deeply nested but valid JSON — should not crash, should fail to find cmd
    std::string msg = R"({"a":{"b":{"c":{"d":{"e":"f"}}}}})";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, DocumentsTopic_GarbageInput) {
    std::string msg = "not json at all!!!";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(documents_topic_, msg);
    EXPECT_EQ(code, -1);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, DocumentsTopic_NoDesiredKeys) {
    std::string msg = R"({
        "previous": {
            "state": {
                "desired": {
                    "other_key": 123
                }
            }
        }
    })";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(documents_topic_, msg);
    // No silent_ota / ctl_rtk_base → items empty, but parse succeeds
    EXPECT_EQ(code, 0);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, DocumentsTopic_NullDesired) {
    std::string msg = R"({"previous":{"state":{"desired":null}}})";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(documents_topic_, msg);
    // desired is null → contains() returns false → items empty → return 0
    EXPECT_EQ(code, 0);
    EXPECT_TRUE(cmds.empty());
}

TEST_F(ParseServiceMessageTest, UnknownTopic_NoCrash) {
    std::string msg = R"({"state":{"desired":{"cmd":"test","data":{}}}})";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(other_topic_, msg);
    // Unknown topic falls through to the ServiceTopic parsing path
    EXPECT_TRUE(code == -1 || code == 0);
}

TEST_F(ParseServiceMessageTest, HugeJsonPayload_NoCrash) {
    // 100KB payload — should not crash
    std::string big_data(100000, 'A');
    std::string msg = R"({"state":{"desired":{"cmd":"volume_ctl","data":")" +
                      big_data + R"("}}})";
    auto [code, err, cmds] = ParseServiceMessageToCommandList(service_topic_, msg);
    EXPECT_EQ(code, 0);
    ASSERT_EQ(cmds.size(), 1u);
    EXPECT_EQ(cmds[0].cmd, "volume_ctl");
}

// ═══════════════════════════════════════════════════════════════════
//  Phase 3: ProtocolCovertJson core parsing tests
// ═══════════════════════════════════════════════════════════════════

class ProtocolCovertJsonTest : public ::testing::Test {
protected:
    ProtocolCovertJson converter;
};

// ── ParamSet / MowConfig — the most complex parser ──────────────

TEST_F(ProtocolCovertJsonTest, MowConfig_NormalFull) {
    ParamSet result;
    const char* json = R"({
        "mow_count": 3,
        "mow_mode": 1,
        "cutter_height": 5,
        "mow_head": 0,
        "rid_switch": 1,
        "enable_adaptive_head": 1,
        "nest_switch": 0,
        "work_mode": 2,
        "restore_default": 0
    })";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_TRUE(result.mow_count.has_value());
    EXPECT_EQ(result.mow_count.value(), 3);
    EXPECT_EQ(result.cutter_height.value(), 5);
    EXPECT_EQ(result.work_mode.value(), 2);
}

TEST_F(ProtocolCovertJsonTest, MowConfig_PartialFields) {
    ParamSet result;
    const char* json = R"({"mow_count": 3})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.mow_count.value(), 3);
    EXPECT_FALSE(result.cutter_height.has_value());
}

TEST_F(ProtocolCovertJsonTest, MowConfig_EmptyObject) {
    ParamSet result;
    const char* json = "{}";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
}

TEST_F(ProtocolCovertJsonTest, MowConfig_InvalidJson) {
    ParamSet result;
    const char* json = "not valid json";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, MowConfig_EmptyString) {
    ParamSet result;
    const char* json = "";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, 0, result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, MowConfig_WrongTypeForIntField) {
    ParamSet result;
    const char* json = R"({"mow_count": "not_a_number"})";
    EXPECT_NO_THROW({
        bool ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
        EXPECT_FALSE(ok);
    });
}

TEST_F(ProtocolCovertJsonTest, MowConfig_NullFieldValue) {
    ParamSet result;
    const char* json = R"({"mow_count": null})";
    EXPECT_NO_THROW({
        bool ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
        // get<int>() on null throws type_error
        EXPECT_FALSE(ok);
    });
}

TEST_F(ProtocolCovertJsonTest, MowConfig_FloatInsteadOfInt) {
    ParamSet result;
    const char* json = R"({"mow_count": 3.14})";
    EXPECT_NO_THROW({
        converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
        // nlohmann::json allows float→int truncation, so this succeeds
    });
}

TEST_F(ProtocolCovertJsonTest, MowConfig_ArrayInsteadOfObject) {
    ParamSet result;
    const char* json = R"([1, 2, 3])";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
    // Array has no "mow_count" etc. → contains() fails → returns true (no field parsed)
    EXPECT_TRUE(ok);
}

TEST_F(ProtocolCovertJsonTest, MowConfig_NestedMowCollect_WrongType) {
    ParamSet result;
    const char* json = R"({"mow_collect": {"mow_count": "bad"}})";
    EXPECT_NO_THROW({
        bool ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json, std::strlen(json), result);
        // get<int>() on "bad" throws → caught → returns false
        EXPECT_FALSE(ok);
    });
}

TEST_F(ProtocolCovertJsonTest, MowConfig_BinaryDataInJson) {
    ParamSet result;
    std::string json = std::string("{\"mow_count\":") + "\x00\x01" + "}";
    EXPECT_NO_THROW({
        converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, json.c_str(), json.size(), result);
    });
}

// ── Volume (simpler ParamSet path) ──────────────────────────────

TEST_F(ProtocolCovertJsonTest, Volume_Normal) {
    ParamSet result;
    const char* json = R"({"volume": 50})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.volume.value(), 50);
}

TEST_F(ProtocolCovertJsonTest, Volume_InvalidJson) {
    ParamSet result;
    const char* json = "###invalid###";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

// ── Rain config ─────────────────────────────────────────────────

TEST_F(ProtocolCovertJsonTest, RainConfig_Normal) {
    ParamSet result;
    const char* json = R"({"switch": 1, "continue_time": 10800})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_RAIN_CONFIG, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.rain_switch.value(), 1);
    EXPECT_EQ(result.rain_continue_time.value(), 10800);
}

// ── Anti-loss switch ────────────────────────────────────────────

TEST_F(ProtocolCovertJsonTest, AntiLoss_BleFormat) {
    ParamSet result;
    const char* json = R"({"status": 1})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_ANTI_LOSS, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.anti_loss_switch.value(), 1);
}

TEST_F(ProtocolCovertJsonTest, AntiLoss_AwsFormat_PlainInt) {
    ParamSet result;
    const char* json = "1";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_ANTI_LOSS, json, std::strlen(json), result);
    // No "status" key → else branch: std::atoi("1") = 1
    EXPECT_TRUE(ok);
}

// ── MowTaskCtrl ─────────────────────────────────────────────────

TEST_F(ProtocolCovertJsonTest, MowTaskCtrl_GlobalStart) {
    MowTaskCtrl result;
    const char* json = "{}";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_TASK_MOW_GLOBAL_START, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.task_cmd, TaskCtrlCmd::START_GLOBAL_MOW_TASK);
}

TEST_F(ProtocolCovertJsonTest, MowTaskCtrl_AreaStart_Normal) {
    MowTaskCtrl result;
    const char* json = R"([1, 2, 3])";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_TASK_MOW_AREA_START, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.task_cmd, TaskCtrlCmd::START_AREA_MOW_TASK);
    EXPECT_TRUE(result.task_data.mow_area_ids.has_value());
}

TEST_F(ProtocolCovertJsonTest, MowTaskCtrl_AreaStart_InvalidJson) {
    MowTaskCtrl result;
    const char* json = "broken{json";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_TASK_MOW_AREA_START, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, MowTaskCtrl_Point_Normal) {
    MowTaskCtrl result;
    const char* json = R"({"x": 100, "y": 200})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_TASK_MOW_POINT, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.task_cmd, TaskCtrlCmd::START_NAV_TASK);
    EXPECT_TRUE(result.task_data.mow_point.has_value());
}

TEST_F(ProtocolCovertJsonTest, MowTaskCtrl_RegionMow_Normal) {
    MowTaskCtrl result;
    const char* json = R"([5, 6])";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_START_REGION_MOW, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.task_cmd, TaskCtrlCmd::START_REGION_MOW);
}

TEST_F(ProtocolCovertJsonTest, MowTaskCtrl_UnknownCmd) {
    MowTaskCtrl result;
    const char* json = "{}";
    bool ok = converter.covert_to_protocol(
        static_cast<EU_IotCmd>(200), json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

// ── MappingCtrl family ──────────────────────────────────────────

TEST_F(ProtocolCovertJsonTest, MappingCtrl_Normal) {
    MappingCtrl result;
    const char* json = R"({"state": "start", "speed_v": 10, "speed_w": 5, "timestamp": 12345})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAPPING, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.state, "start");
    EXPECT_EQ(result.speed_v, 10);
}

TEST_F(ProtocolCovertJsonTest, MappingCtrl_ZeroLen) {
    MappingCtrl result;
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAPPING, "", 0, result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, MappingCtrl_InvalidJson) {
    MappingCtrl result;
    EXPECT_NO_THROW({
        bool ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_MAPPING, "not json", 8, result);
        EXPECT_FALSE(ok);
    });
}

TEST_F(ProtocolCovertJsonTest, MappingCtrl_NoStateKey) {
    MappingCtrl result;
    const char* json = R"({"speed_v": 10})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAPPING, json, std::strlen(json), result);
    // "state" missing → bret stays false → return false
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, MappingCtrl_TypeMismatchSpeedV) {
    MappingCtrl result;
    const char* json = R"({"state": "start", "speed_v": "not_int"})";
    EXPECT_NO_THROW({
        bool ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_MAPPING, json, std::strlen(json), result);
        EXPECT_FALSE(ok);
    });
}

TEST_F(ProtocolCovertJsonTest, DumpMappingCtrl_Normal) {
    DumpMappingCtrl result;
    const char* json = R"({
        "state": "start",
        "dump_grass_areas": [{"id": 1, "vertexs": [[1,2],[3,4]]}]
    })";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAPPING_DUMP, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.dump_grass_areas.size(), 1u);
}

TEST_F(ProtocolCovertJsonTest, DumpMappingCtrl_InvalidAreasType) {
    DumpMappingCtrl result;
    const char* json = R"({"state": "start", "dump_grass_areas": "should_be_array"})";
    EXPECT_NO_THROW({
        bool ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_MAPPING_DUMP, json, std::strlen(json), result);
        EXPECT_FALSE(ok);
    });
}

TEST_F(ProtocolCovertJsonTest, BridgeMappingCtrl_Normal) {
    BridgeMappingCtrl result;
    const char* json = R"({"state": "start", "id": [1, 2, 3]})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_ECEL_BRIGE, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.id.size(), 3u);
}

TEST_F(ProtocolCovertJsonTest, BridgeMappingCtrl_InvalidIdType) {
    BridgeMappingCtrl result;
    const char* json = R"({"state": "start", "id": "not_int_array"})";
    EXPECT_NO_THROW({
        bool ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_ECEL_BRIGE, json, std::strlen(json), result);
        EXPECT_FALSE(ok);
    });
}

TEST_F(ProtocolCovertJsonTest, BorderMappingCtrl_Normal) {
    BorderMappingCtrl result;
    const char* json = R"({
        "state": "start",
        "x": 100, "y": 200,
        "points": [[1,2],[3,4],[5,6]]
    })";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAPPING_BORDER, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.points.size(), 3u);
}

TEST_F(ProtocolCovertJsonTest, BorderMappingCtrl_InvalidPointsType) {
    BorderMappingCtrl result;
    const char* json = R"({"state": "start", "points": "bad"})";
    EXPECT_NO_THROW({
        bool ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_MAPPING_BORDER, json, std::strlen(json), result);
        EXPECT_FALSE(ok);
    });
}

// ── Methods WITHOUT try-catch (crash risk!) ─────────────────────
// These tests verify current behavior. After Phase 5 hardening,
// they should all return false instead of potentially crashing.

TEST_F(ProtocolCovertJsonTest, AntiLossRadius_NoCrashOnInvalidJson) {
    AntiLossRadius result;
    bool ok = false;
    EXPECT_NO_THROW({
        ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CTRL_ANTO_LOSS_RADIUS,
            "not_json", 8, result);
    });
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, AntiLossRadius_Normal) {
    AntiLossRadius result;
    const char* json = R"({"data": 100})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_ANTO_LOSS_RADIUS, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.radius, 100);
}

TEST_F(ProtocolCovertJsonTest, AntiLossRadius_EmptyString) {
    AntiLossRadius result;
    bool ok = false;
    EXPECT_NO_THROW({
        ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CTRL_ANTO_LOSS_RADIUS, "", 0, result);
    });
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, ReqAllMappingPath_NoCrashOnInvalidJson) {
    ReqAllMappingPath result;
    bool ok = false;
    EXPECT_NO_THROW({
        ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH,
            "not_json", 8, result);
    });
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, ReqAllMappingPath_Normal) {
    ReqAllMappingPath result;
    const char* json = R"({"start_pos": 5})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.start_pos, 5);
}

TEST_F(ProtocolCovertJsonTest, ReqAllMappingPath_InvalidStartPosType) {
    ReqAllMappingPath result;
    const char* json = R"({"start_pos": "not_a_number"})";
    EXPECT_NO_THROW({
        converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH, json, std::strlen(json), result);
    });
    // start_pos is not integer (is_number_integer check fails), so it's skipped
    // parse succeeds but start_pos is not set — returns true
}

TEST_F(ProtocolCovertJsonTest, MowRemote_NoCrashOnInvalidJson) {
    MowRemote result;
    bool ok = false;
    EXPECT_NO_THROW({
        ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CTRL_MOW_REMOTE,
            "not_json", 8, result);
    });
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, MowRemote_Normal) {
    MowRemote result;
    const char* json = R"({"cutter_height": 5, "cutter_ctl": 1})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_MOW_REMOTE, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.cutter_height, 5);
    EXPECT_EQ(result.cutter_ctl, 1);
}

TEST_F(ProtocolCovertJsonTest, MowRemote_WrongFieldType) {
    MowRemote result;
    const char* json = R"({"cutter_height": "bad"})";
    bool ok = false;
    EXPECT_NO_THROW({
        ok = converter.covert_to_protocol(
            EU_IotCmd::IOT_CMD_CTRL_MOW_REMOTE, json, std::strlen(json), result);
    });
    EXPECT_FALSE(ok);
}

// ── JSON_TO_PROTOCOL macro coverage ─────────────────────────────
// These commands use the JSON_TO_PROTOCOL macro

TEST_F(ProtocolCovertJsonTest, DistributionNet_Normal) {
    DistributionNet result;
    const char* json = R"({"ssid": "MyWiFi", "password": "secret123"})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_DISTRIBUTE_NET, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.ssid, "MyWiFi");
}

TEST_F(ProtocolCovertJsonTest, DistributionNet_InvalidJson) {
    DistributionNet result;
    const char* json = "broken{json";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_DISTRIBUTE_NET, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, PinInput_Normal) {
    PinInput result;
    const char* json = R"({"pin_code": 1234})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_PIN_INPUT, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.pin_code, 1234);
}

TEST_F(ProtocolCovertJsonTest, PinInput_InvalidJson) {
    PinInput result;
    const char* json = "null";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_PIN_INPUT, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, LocalTime_Normal) {
    LocalTime result;
    const char* json = R"({"time_zone": 8, "year": 2025, "month": 6, "day": 5,
                          "hour": 14, "minute": 30, "second": 0, "week": 3})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_LOCAL_TIME, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.time_zone, 8);
    EXPECT_EQ(result.year, 2025);
}

TEST_F(ProtocolCovertJsonTest, RemoteControl_Normal) {
    RemoteControl result;
    const char* json = R"({"speed_v": 100, "speed_w": -50})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_REMOTE_CTRL, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.speed_v, 100);
}

TEST_F(ProtocolCovertJsonTest, RemoteControl_InvalidJson) {
    RemoteControl result;
    const char* json = "12345";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_REMOTE_CTRL, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, AreaSetCtrl_Normal) {
    AreaSetCtrl result;
    const char* json = R"({"forbid_areas": [{"id": 1, "vertexs": [[1,2],[3,4]]}]})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAP_AREA_SET, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.forbid_areas.size(), 1u);
}

TEST_F(ProtocolCovertJsonTest, AreaSetCtrl_InvalidJson) {
    AreaSetCtrl result;
    const char* json = "garbage";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAP_AREA_SET, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, ClearRTKMove_Normal) {
    ClearRTKMove result;
    const char* json = R"({"is_move": 1})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_CLEAR_RTK_MOVE, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.is_move, 1);
}

TEST_F(ProtocolCovertJsonTest, SetOpenLightInfo_Normal) {
    SetOpenLightInfo result;
    const char* json = R"({"light_switch": 1})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_SET_OPEN_LIGHT_INFO, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.light_switch, 1);
}

TEST_F(ProtocolCovertJsonTest, EdgeCutCtrl_Normal) {
    EdgeCutCtrl result;
    const char* json = R"({"edge_switch": 1})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_EDGE_CUT, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.edge_switch, 1);
}

TEST_F(ProtocolCovertJsonTest, EdgeCutCtrl_InvalidJson) {
    EdgeCutCtrl result;
    const char* json = "garbage";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_EDGE_CUT, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

// ── DeviceConfig & NetConfig ────────────────────────────────────

TEST_F(ProtocolCovertJsonTest, DeviceConfig_Normal) {
    DeviceConfig result;
    const char* json = R"({
        "volume": 50,
        "log_switch": 1,
        "anti_loss_switch": 0,
        "anti_loss_radius": 100
    })";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_DEVICE_CONFIG, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.volume.value(), 50);
    EXPECT_EQ(result.anti_loss_radius.value(), 100);
}

TEST_F(ProtocolCovertJsonTest, DeviceConfig_InvalidJson) {
    DeviceConfig result;
    const char* json = "{{invalid}";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_DEVICE_CONFIG, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertJsonTest, NetConfig_Normal) {
    NetConfig result;
    const char* json = R"({"wifi_switch": 1, "fourg_switch": 0})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_NET_CONFIG, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.wifi_switch.value(), 1);
}

TEST_F(ProtocolCovertJsonTest, NetConfig_InvalidJson) {
    NetConfig result;
    const char* json = "not json";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_NET_CONFIG, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

// ── CtlRtkBaseSet ───────────────────────────────────────────────

TEST_F(ProtocolCovertJsonTest, CtlRtkBaseSet_Normal) {
    CtlRtkBaseSet result;
    const char* json = R"({"rtk_base_state": 2, "nrtk_base_sdk": 1})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTL_RTK_BASE_SET, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.rtk_base_state.value(), 2);
}

TEST_F(ProtocolCovertJsonTest, CtlRtkBaseSet_InvalidJson) {
    CtlRtkBaseSet result;
    const char* json = "{{invalid}";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTL_RTK_BASE_SET, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

// ── NestParamSet ────────────────────────────────────────────────

TEST_F(ProtocolCovertJsonTest, NestParamSet_Normal) {
    NestParamSet result;
    const char* json = R"({"mow_count": 3, "cutter_height": 5})";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_NEST_MOW_CONFIG, json, std::strlen(json), result);
    EXPECT_TRUE(ok);
    EXPECT_EQ(result.mow_count.value(), 3);
}

TEST_F(ProtocolCovertJsonTest, NestParamSet_InvalidJson) {
    NestParamSet result;
    const char* json = "broken";
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CONFIG_NEST_MOW_CONFIG, json, std::strlen(json), result);
    EXPECT_FALSE(ok);
}

// ── Commands that return true without parsing ───────────────────

TEST_F(ProtocolCovertJsonTest, FactoryReset_AlwaysTrue) {
    FactoryReset result;
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_FACTORY_RESET, "anything", 8, result);
    EXPECT_TRUE(ok);
}

TEST_F(ProtocolCovertJsonTest, FindDev_AlwaysTrue) {
    FindDev result;
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_CTRL_FIND_DEV, "", 0, result);
    EXPECT_TRUE(ok);
}

TEST_F(ProtocolCovertJsonTest, DeleteMap_AlwaysTrue) {
    DeleteMap result;
    bool ok = converter.covert_to_protocol(
        EU_IotCmd::IOT_CMD_MAP_DELETE_MAP, "", 0, result);
    EXPECT_TRUE(ok);
}

// ═══════════════════════════════════════════════════════════════════
//  Phase 4: ProtocolCovert integration tests
// ═══════════════════════════════════════════════════════════════════

class ProtocolCovertIntegrationTest : public ::testing::Test {
protected:
    ProtocolCovert converter;
};

TEST_F(ProtocolCovertIntegrationTest, InvalidCovertType_ReturnsFalse) {
    ProtocolAnyType data;
    bool ok = converter.CovertToProtocolData(
        EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET,
        EU_ProtocolCovertType::COVERT_TYPE_NONE,
        R"({"volume": 50})", 14, data);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertIntegrationTest, UnknownIotCmd_ReturnsFalse) {
    ProtocolAnyType data;
    bool ok = converter.CovertToProtocolData(
        static_cast<EU_IotCmd>(0xFF),
        EU_ProtocolCovertType::COVERT_TYPE_JSON,
        "{}", 2, data);
    EXPECT_FALSE(ok);
}

TEST_F(ProtocolCovertIntegrationTest, VolumeCmd_Normal) {
    ProtocolAnyType data;
    const char* json = R"({"volume": 50})";
    bool ok = converter.CovertToProtocolData(
        EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET,
        EU_ProtocolCovertType::COVERT_TYPE_JSON,
        json, std::strlen(json), data);
    EXPECT_TRUE(ok);
    // Verify the variant holds ParamSet
    auto* ps = std::get_if<ParamSet>(&data);
    ASSERT_NE(ps, nullptr);
    EXPECT_EQ(ps->volume.value(), 50);
}

TEST_F(ProtocolCovertIntegrationTest, MowStartCmd_Normal) {
    ProtocolAnyType data;
    const char* json = "{}";
    bool ok = converter.CovertToProtocolData(
        EU_IotCmd::IOT_CMD_TASK_MOW_GLOBAL_START,
        EU_ProtocolCovertType::COVERT_TYPE_JSON,
        json, std::strlen(json), data);
    EXPECT_TRUE(ok);
    auto* mtc = std::get_if<MowTaskCtrl>(&data);
    ASSERT_NE(mtc, nullptr);
    EXPECT_EQ(mtc->task_cmd, TaskCtrlCmd::START_GLOBAL_MOW_TASK);
}

TEST_F(ProtocolCovertIntegrationTest, MappingCmd_Normal) {
    ProtocolAnyType data;
    const char* json = R"({"state": "start"})";
    bool ok = converter.CovertToProtocolData(
        EU_IotCmd::IOT_CMD_MAPPING,
        EU_ProtocolCovertType::COVERT_TYPE_JSON,
        json, std::strlen(json), data);
    EXPECT_TRUE(ok);
    auto* mc = std::get_if<MappingCtrl>(&data);
    ASSERT_NE(mc, nullptr);
    EXPECT_EQ(mc->state, "start");
}

// ── Sweep all registered commands with empty/garbage ────────────

TEST_F(ProtocolCovertIntegrationTest, AllCommands_GarbageInput_NoCrash) {
    // A representative sample of commands covering all handler types
    std::vector<EU_IotCmd> cmds = {
        EU_IotCmd::IOT_CMD_CONFIG_DISTRIBUTE_NET,
        EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET,
        EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG,
        EU_IotCmd::IOT_CMD_CONFIG_RAIN_CONFIG,
        EU_IotCmd::IOT_CMD_CONFIG_ANTI_LOSS,
        EU_IotCmd::IOT_CMD_CONFIG_LOG_SWITCH,
        EU_IotCmd::IOT_CMD_CONFIG_INDOOR_SWITCH,
        EU_IotCmd::IOT_CMD_CONFIG_VOICE_SET,
        EU_IotCmd::IOT_CMD_CONFIG_DRC_SWITCH,
        EU_IotCmd::IOT_CMD_CONFIG_REQ_ALL,
        EU_IotCmd::IOT_CMD_CONFIG_NEST_MOW_CONFIG,
        EU_IotCmd::IOT_CMD_TASK_MOW_GLOBAL_START,
        EU_IotCmd::IOT_CMD_TASK_MOW_AREA_START,
        EU_IotCmd::IOT_CMD_TASK_MOW_PAUSE,
        EU_IotCmd::IOT_CMD_TASK_MOW_STOP,
        EU_IotCmd::IOT_CMD_TASK_MOW_POINT,
        EU_IotCmd::IOT_CMD_TASK_CHARGE_START,
        EU_IotCmd::IOT_CMD_MAPPING,
        EU_IotCmd::IOT_CMD_FORBID_MAPPING,
        EU_IotCmd::IOT_CMD_MAPPING_DUMP,
        EU_IotCmd::IOT_CMD_ECEL_BRIGE,
        EU_IotCmd::IOT_CMD_MAPPING_BORDER,
        EU_IotCmd::IOT_CMD_MAP_AREA_SET,
        EU_IotCmd::IOT_CMD_CTRL_PIN_INPUT,
        EU_IotCmd::IOT_CMD_CTRL_LOCAL_TIME,
        EU_IotCmd::IOT_CMD_CTRL_REMOTE_CTRL,
        EU_IotCmd::IOT_CMD_CTRL_DEVICE_CONFIG,
        EU_IotCmd::IOT_CMD_CONFIG_NET_CONFIG,
        EU_IotCmd::IOT_CMD_CTRL_ANTO_LOSS_RADIUS,
        EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH,
        EU_IotCmd::IOT_CMD_CTRL_MOW_REMOTE,
        EU_IotCmd::IOT_CMD_TASK_MOW_REGULAR,
        EU_IotCmd::IOT_CMD_MULTI_MAP_CTL,
        EU_IotCmd::IOT_CMD_CTL_RTK_BASE_SET,
        EU_IotCmd::IOT_CMD_CONFIG_SYNC_POSITION,
        EU_IotCmd::IOT_CMD_SET_OPEN_LIGHT_INFO,
    };

    const char* garbage = "\xDE\xAD\xBE\xEF\x00\xFF";
    for (auto cmd : cmds) {
        EXPECT_NO_THROW({
            ProtocolAnyType data;
            converter.CovertToProtocolData(
                cmd,
                EU_ProtocolCovertType::COVERT_TYPE_JSON,
                garbage, 6, data);
        }) << "Crashed on cmd=" << static_cast<int>(cmd);
    }
}

TEST_F(ProtocolCovertIntegrationTest, AllCommands_EmptyString_NoCrash) {
    std::vector<EU_IotCmd> cmds = {
        EU_IotCmd::IOT_CMD_CONFIG_DISTRIBUTE_NET,
        EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET,
        EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG,
        EU_IotCmd::IOT_CMD_TASK_MOW_GLOBAL_START,
        EU_IotCmd::IOT_CMD_MAPPING,
        EU_IotCmd::IOT_CMD_CTRL_PIN_INPUT,
        EU_IotCmd::IOT_CMD_CTRL_MOW_REMOTE,
        EU_IotCmd::IOT_CMD_CTRL_ANTO_LOSS_RADIUS,
        EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH,
    };

    for (auto cmd : cmds) {
        EXPECT_NO_THROW({
            ProtocolAnyType data;
            converter.CovertToProtocolData(
                cmd,
                EU_ProtocolCovertType::COVERT_TYPE_JSON,
                "", 0, data);
        }) << "Crashed on cmd=" << static_cast<int>(cmd);
    }
}

// ═══════════════════════════════════════════════════════════════════
//  BLE command mapping test (verify ble_protocol_map coverage)
// ═══════════════════════════════════════════════════════════════════

TEST(BleProtocolMapTest, AllBleCommandsHaveMapping) {
    // Verify that every BLE byte command in the map resolves to a valid IoT cmd
    for (const auto& [ble_cmd, iot_cmd] : ble_protocol_map) {
        EXPECT_NE(iot_cmd, EU_IotCmd::IOT_CMD_NONE)
            << "BLE cmd " << static_cast<int>(ble_cmd) << " maps to IOT_CMD_NONE";
    }
    // Verify the map is not empty
    EXPECT_GT(ble_protocol_map.size(), 30u);
}

TEST(BleProtocolMapTest, BleCommands_GarbageViaCovert_NoCrash) {
    ProtocolCovert converter;
    const char* garbage = "not_json_data!!!";

    for (const auto& [ble_cmd, iot_cmd] : ble_protocol_map) {
        EXPECT_NO_THROW({
            ProtocolAnyType data;
            converter.CovertToProtocolData(
                iot_cmd,
                EU_ProtocolCovertType::COVERT_TYPE_JSON,
                garbage, std::strlen(garbage), data);
        }) << "Crash on BLE cmd=" << static_cast<int>(ble_cmd)
           << " iot_cmd=" << static_cast<int>(iot_cmd);
    }
}

// ═══════════════════════════════════════════════════════════════════
//  main() is provided by gtest_main.cc
// ═══════════════════════════════════════════════════════════════════
