#include "simdjson.h"
#include "test_builder.h"
#include <string>
#include <vector>

using namespace simdjson;

namespace builder_tests {

  bool test_enum_serialization() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    enum class Color {
      Red,
      Green,
      Blue
    };

    struct EnumStruct {
      Color color;
      int value;
    };

    EnumStruct test{Color::Red, 42};
    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json));
    // Enum should be serialized as string (Red)
    ASSERT_TRUE(json.find("\"color\":\"Red\"") != std::string::npos);
    ASSERT_TRUE(json.find("\"value\":42") != std::string::npos);

    // Test different enum values
    test.color = Color::Green;
    std::string json2;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json2));
    ASSERT_TRUE(json2.find("\"color\":\"Green\"") != std::string::npos);

    test.color = Color::Blue;
    std::string json3;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json3));
    ASSERT_TRUE(json3.find("\"color\":\"Blue\"") != std::string::npos);
#endif
    TEST_SUCCEED();
  }

  bool test_enum_deserialization() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    enum class Status {
      Active,
      Inactive,
      Pending
    };

    struct StatusStruct {
      Status status{};
      std::string name{};
    };

    // Test deserialization of different enum values with string representation
    auto json1 = R"({"status":"Active","name":"test1"})"_padded;
    ondemand::parser parser1;
    ondemand::document doc_result1;
    ASSERT_SUCCESS(parser1.iterate(json1).get(doc_result1));
    StatusStruct deserialized1;
    ASSERT_SUCCESS(doc_result1.get<StatusStruct>().get(deserialized1));

    ASSERT_TRUE(deserialized1.status == Status::Active);
    ASSERT_EQUAL(deserialized1.name, "test1");

    // Test Status::Inactive
    auto json2 = R"({"status":"Inactive","name":"test2"})"_padded;
    ondemand::parser parser2;
    ondemand::document doc_result2;
    ASSERT_SUCCESS(parser2.iterate(json2).get(doc_result2));

    StatusStruct deserialized2;
    ASSERT_SUCCESS(doc_result2.get<StatusStruct>().get(deserialized2));

    ASSERT_TRUE(deserialized2.status == Status::Inactive);
    ASSERT_EQUAL(deserialized2.name, "test2");

    // Test Status::Pending
    std::string json3 = "{\"status\":\"Pending\",\"name\":\"test3\"}";
    ondemand::parser parser3;
    ondemand::document doc_result3;
    ASSERT_SUCCESS(parser3.iterate(pad(json3)).get(doc_result3));

    StatusStruct deserialized3;
    ASSERT_SUCCESS(doc_result3.get<StatusStruct>().get(deserialized3));

    ASSERT_TRUE(deserialized3.status == Status::Pending);
    ASSERT_EQUAL(deserialized3.name, "test3");
#endif
    TEST_SUCCEED();
  }

  bool test_enum_round_trip() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    enum class Priority {
      Low,
      Medium,
      High,
      Critical
    };

    struct Task {
      Priority priority{};
      std::string description{};
      int id{};
    };

    Task original{Priority::High, "Important task", 123};

    // Serialize
    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(original).get(json));
    ASSERT_TRUE(json.find("\"priority\":\"High\"") != std::string::npos); // High as string
    ASSERT_TRUE(json.find("\"description\":\"Important task\"") != std::string::npos);
    ASSERT_TRUE(json.find("\"id\":123") != std::string::npos);

    // Deserialize
    ondemand::parser parser;
    std::cout << json << std::endl;
    ondemand::document doc_result;
    ASSERT_SUCCESS(parser.iterate(pad(json)).get(doc_result));

    Task deserialized;
    ASSERT_SUCCESS(doc_result.get<Task>().get(deserialized));

    ASSERT_TRUE(deserialized.priority == Priority::High);
    ASSERT_EQUAL(deserialized.description, "Important task");
    ASSERT_EQUAL(deserialized.id, 123);
#endif
    TEST_SUCCEED();
  }

  bool test_enum_with_underlying_type() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    enum class ErrorCode : int {
      Success = 0,
      NotFound = 404,
      ServerError = 500
    };

    struct Response {
      ErrorCode error{};
      std::string message{};
    };

    Response test{ErrorCode::NotFound, "Resource not found"};

    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json));
    ASSERT_TRUE(json.find("\"error\":\"NotFound\"") != std::string::npos);
    ASSERT_TRUE(json.find("\"message\":\"Resource not found\"") != std::string::npos);

    // Test round-trip
    ondemand::parser parser;
    ondemand::document doc_result;
    ASSERT_SUCCESS(parser.iterate(pad(json)).get(doc_result));
    Response deserialized;
    ASSERT_SUCCESS(doc_result.get<Response>().get(deserialized));

    ASSERT_TRUE(deserialized.error == ErrorCode::NotFound);
    ASSERT_EQUAL(deserialized.message, "Resource not found");
#endif
    TEST_SUCCEED();
  }

  bool test_multiple_enums() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    enum class Day {
      Monday,
      Tuesday,
      Wednesday,
      Thursday,
      Friday,
      Saturday,
      Sunday
    };

    enum class Month {
      January,
      February,
      March,
      April,
      May,
      June,
      July,
      August,
      September,
      October,
      November,
      December
    };

    struct Date {
      Day day;
      Month month;
      int year;
    };

    Date test{Day::Friday, Month::July, 2024};

    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json));
    ASSERT_TRUE(json.find("\"day\":\"Friday\"") != std::string::npos);      // Friday as string
    ASSERT_TRUE(json.find("\"month\":\"July\"") != std::string::npos);    // July as string
    ASSERT_TRUE(json.find("\"year\":2024") != std::string::npos);

    // Test round-trip
    ondemand::parser parser;
    auto doc_result = parser.iterate(pad(json));
    ASSERT_SUCCESS(doc_result);
    Date deserialized;
    ASSERT_SUCCESS(doc_result.get<Date>().get(deserialized));
    ASSERT_TRUE(deserialized.day == Day::Friday);
    ASSERT_TRUE(deserialized.month == Month::July);
    ASSERT_EQUAL(deserialized.year, 2024);
#endif
    TEST_SUCCEED();
  }

  bool test_enum_value_ranges() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    // Exactly 256 slots, with the largest value declared first.
    enum class Holes : int16_t { high = 127, zero = 0, low = -128, alias = 0 };
    std::string json;
    ASSERT_SUCCESS(simdjson::to_json(std::vector<Holes>{
        Holes::low, Holes(-1), Holes::alias, Holes::high, Holes(-129), Holes(128)}).get(json));
    ASSERT_EQUAL(json, R"(["low",-1,"zero","high",-129,128])");

    // One slot too many for a table. The first name still wins.
    enum class Sparse { low = -128, high = 128, alias = 128 };
    ASSERT_SUCCESS(simdjson::to_json(std::vector<Sparse>{
        Sparse::low, Sparse(0), Sparse::alias}).get(json));
    ASSERT_EQUAL(json, R"(["low",0,"high"])");

    enum class Top : uint64_t { x = UINT64_MAX - 1, y = UINT64_MAX };
    ASSERT_SUCCESS(simdjson::to_json(std::vector<Top>{Top::x, Top::y, Top(0)}).get(json));
    ASSERT_EQUAL(json, R"(["x","y",0])");

    enum class Full : uint64_t { low = 0, high = UINT64_MAX };
    ASSERT_SUCCESS(simdjson::to_json(std::vector<Full>{Full::low, Full::high, Full(7)}).get(json));
    ASSERT_EQUAL(json, R"(["low","high",7])");

    enum class Empty : int8_t {};
    ASSERT_SUCCESS(simdjson::to_json(std::vector<Empty>{Empty(-128), Empty(127)}).get(json));
    ASSERT_EQUAL(json, "[-128,127]");
#endif
    TEST_SUCCEED();
  }

  bool run() {
    return test_enum_serialization() &&
           test_enum_deserialization() &&
           test_enum_round_trip() &&
           test_enum_with_underlying_type() &&
           test_multiple_enums() &&
           test_enum_value_ranges();
  }

} // namespace builder_tests

int main(int argc, char *argv[]) {
  return test_main(argc, argv, builder_tests::run);
}
