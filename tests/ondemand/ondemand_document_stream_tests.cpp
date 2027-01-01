#include <string>
using namespace std::string_literals;

#include "simdjson.h"
#include "test_ondemand.h"

using namespace simdjson;

namespace document_stream_tests {

    template <typename T>
    bool process_doc(T &docref) {
        int64_t val{};
        ASSERT_SUCCESS(docref.at_pointer("/4").get(val));
        ASSERT_EQUAL(val, 5);
        return true;
    }
    bool truncated_utf8() {
        TEST_START();
        // truncated UTF-8
        auto json = "\"document1\" \xC3"_padded;

        ondemand::parser parser;
        ondemand::document_stream stream;
        auto oderror = parser.iterate_many(json).get(stream);
        if (oderror) {
          std::cerr << "ondemand iterate_many error: " << oderror << std::endl;
          return false;
        }
        int document_index = 0;
        auto i = stream.begin();
        for (; i != stream.end(); ++i) {
            ondemand::document_reference doc;
            auto err = (*i).get(doc);
            document_index++;
            // With the fallback routine, we might detect a 'document' since
            // it does not do UTF-8 validation in stage one, but it will do
            // so when we access the document.
            if(err == SUCCESS) {
                std::string_view document_string;
                err = doc.get_string().get(document_string);
            }
            if((err == SUCCESS) && (document_index != 1)) {
              std::cerr << "Only the first document should be valid." << std::endl;
              return false;
            }
            if((err != SUCCESS) && (document_index != 2)) {
              std::cerr << "ondemand iterate_many error: " << err << std::endl;
              return false;
            }
        }
        if(document_index < 1) {
          std::cerr << "ondemand should have accessed at least one document" << std::endl;
          return false;
        }
        TEST_SUCCEED();
    }
    bool issue1729() {
        // This example is not a good application of iterate_many since there is
        // a single JSON document.
        TEST_START();
        auto json = R"({
	"t": 5649,
	"ng": 5,
	"lu": 4086,
	"g": [{
			"t": "Temps",
			"xvy": 0,
			"pd": 60,
			"sz": 3,
			"l": [
				"Low Temp",
				"High Temp",
				"Smooth Avg"
			],
			"c": [
				"green",
				"orange",
				"cyan"
			],
			"d": [
				80.48750305,
				80.82499694,
				80.65625
			]
		},
		{
			"t": "Pump Status",
			"xvy": 0,
			"pd": 60,
			"sz": 3,
			"l": [
				"Pump",
				"Thermal",
				"Light"
			],
			"c": [
				"green",
				"orange",
				"cyan"
			],
			"d": [
				0,
				0,
				0
			]
		},
		{
			"t": "Lux",
			"xvy": 0,
			"pd": 60,
			"sz": 4,
			"l": [
				"Value",
				"Smooth",
				"Low",
				"High"
			],
			"c": [
				"green",
				"orange",
				"cyan",
				"yellow"
			],
			"d": [
				2274.62939453,
				2277.45947265,
				4050,
				4500
			]
		},
		{
			"t": "Temp Diff",
			"xvy": 0,
			"pd": 60,
			"sz": 4,
			"l": [
				"dFarenheit",
				"sum",
				"Low",
				"High"
			],
			"c": [
				"green",
				"orange",
				"cyan",
				"yellow"
			],
			"d": [
				0,
				0,
				0.5,
				10
			]
		},
		{
			"t": "Power",
			"xvy": 0,
			"pd": 60,
			"sz": 3,
			"l": [
				"watts (est. light) ",
				"watts (1.9~gpm) ",
				"watts (1gpm) "
			],
			"c": [
				"green",
				"orange",
				"cyan"
			],
			"d": [
				181.78063964,
				114.88922882,
				59.35943603
			]
		}
	]
})"_padded;

        ondemand::parser parser;
        ondemand::document_stream stream;
        auto oderror = parser.iterate_many(json).get(stream);
        if (oderror) {
          std::cerr << "ondemand iterate_many error: " << oderror << std::endl;
          return false;
        }
        auto i = stream.begin();
        for (; i != stream.end(); ++i) {
            ondemand::document_reference doc;
            auto err = (*i).get(doc);
            if(err != SUCCESS) {
              std::cerr << "ondemand iterate_many error: " << err << std::endl;
              return false;
            }
        }
        TEST_SUCCEED();
    }

    bool issue2170() {
        TEST_START();
        auto json = R"(1 2 3)"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        auto i = stream.begin();
        size_t count{0};
        std::vector<size_t> indexes = { 0, 2, 4 };
        std::vector<std::string_view> expected = { "1", "2", "3" };

        for(; i != stream.end(); ++i) {
            ASSERT_SUCCESS(i.error());
            ASSERT_TRUE(count < 3);
            ASSERT_EQUAL(i.current_index(), indexes[count]);
            ASSERT_EQUAL(i.source(), expected[count]);
            count++;
        }
        TEST_SUCCEED();
    }

    bool issue2181() {
        TEST_START();
        auto json = R"(1 2 34)"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        auto i = stream.begin();
        size_t count{0};
        std::vector<size_t> indexes = { 0, 2, 4 };
        std::vector<std::string_view> expected = { "1", "2", "34" };

        for(; i != stream.end(); ++i) {
            ASSERT_SUCCESS(i.error());
            ASSERT_TRUE(count < 3);
            ASSERT_EQUAL(i.current_index(), indexes[count]);
            ASSERT_EQUAL(i.source(), expected[count]);
            count++;
        }
        TEST_SUCCEED();
    }

    bool issue_non_ascii_separator_source() {
        TEST_START();
        std::string bytes = "1 ";
        bytes.push_back(char(0xFF));
        bytes += " 2";
        simdjson::padded_string json(bytes);

        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));

        auto i = stream.begin();
        ASSERT_TRUE(i != stream.end());
        std::string_view source = i.source();
        ASSERT_TRUE(!source.empty());
        ASSERT_EQUAL(source.front(), '1');
        TEST_SUCCEED();
    }

    bool issue1977() {
        TEST_START();
        std::string json = R"( 1111 })";
        ondemand::parser odparser;
        ondemand::document_stream odstream;
        ASSERT_SUCCESS(odparser.iterate_many(json).get(odstream));

        auto i = odstream.begin();
        for (; i != odstream.end(); ++i) {
            ASSERT_TRUE(false);
        }
        ASSERT_TRUE(i.current_index() == 0);
        TEST_SUCCEED();
    }

    bool issue1683() {
        TEST_START();
        std::string json = R"([1,2,3,4,5]
[1,2,3,4,5]
[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,97,98,99,100]
[1,2,3,4,5])";

        ondemand::parser odparser;
        ondemand::document_stream odstream;

        // iterate_many all at once
        auto oderror = odparser.iterate_many(json, 50).get(odstream);
        if (oderror) { std::cerr << "ondemand iterate_many error: " << oderror << std::endl; return false; }

        size_t currindex = 0;
        auto i = odstream.begin();
        for (; i != odstream.end(); ++i) {
            ondemand::document_reference doc;
            auto err = (*i).get(doc);
            if(err == SUCCESS) { if(!process_doc(doc)) {return false; } }
            currindex = i.current_index();
            if (err == simdjson::CAPACITY) {
                ASSERT_EQUAL(currindex, 24);
                ASSERT_EQUAL(odstream.truncated_bytes(), 305);
                break;
            } else if (err) {
               TEST_FAIL("ondemand: error accessing jsonpointer: "s + simdjson::error_message(err));
            }
        }
        ASSERT_EQUAL(odstream.truncated_bytes(), 305);

        // iterate line-by-line
        std::stringstream ss(json);
        std::string oneline;
        oneline.reserve(json.size() + SIMDJSON_PADDING);
        while (getline(ss, oneline)) {
            ondemand::document doc;
            ASSERT_SUCCESS(odparser.iterate(oneline).get(doc));
            if( ! process_doc(doc) ) { return false; }
        }
        TEST_SUCCEED();
    }

    bool simple_document_iteration() {
        TEST_START();
        auto json = R"([1,[1,2]] {"a":1,"b":2} {"o":{"1":1,"2":2}} [1,2,3])"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        std::string_view expected[4] = {"[1,[1,2]]", "{\"a\":1,\"b\":2}", "{\"o\":{\"1\":1,\"2\":2}}", "[1,2,3]"};
        size_t counter{0};
        for(auto doc : stream) {
            ASSERT_TRUE(counter < 4);
            std::string_view view;
            ASSERT_SUCCESS(to_json_string(doc).get(view));
            ASSERT_EQUAL(view, expected[counter++]);
        }
        ASSERT_EQUAL(counter, 4);
        TEST_SUCCEED();
    }

    bool simple_document_iteration_multiple_batches() {
        TEST_START();
        auto json = R"([1,[1,2]] {"a":1,"b":2} {"o":{"1":1,"2":2}} [1,2,3])"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json,32).get(stream));
        std::string_view expected[4] = {"[1,[1,2]]", "{\"a\":1,\"b\":2}", "{\"o\":{\"1\":1,\"2\":2}}", "[1,2,3]"};
        size_t counter{0};
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_TRUE(counter < 4);
            ASSERT_EQUAL(i.source(), expected[counter++]);
        }
        ASSERT_EQUAL(counter, 4);
        TEST_SUCCEED();
    }

    bool simple_document_iteration_with_parsing() {
        TEST_START();
        auto json = R"([1,[1,2]] {"a":1,"b":2} {"o":{"1":1,"2":2}} [1,2,3])"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        std::string_view expected[4] = {"[1,[1,2]]", "{\"a\":1,\"b\":2}", "{\"o\":{\"1\":1,\"2\":2}}", "[1,2,3]"};
        size_t counter{0};
        auto i = stream.begin();
        int64_t x;

        ASSERT_EQUAL(i.source(),expected[counter++]);
        ASSERT_SUCCESS( (*i).at_pointer("/1/1").get(x) );
        ASSERT_EQUAL(x,2);
        ++i;

        ASSERT_EQUAL(i.source(),expected[counter++]);
        simdjson_result<ondemand::document_reference> xxx = *i;
        ASSERT_SUCCESS( xxx.find_field("a").get(x) );
        ASSERT_EQUAL(x,1);
        ++i;

        ASSERT_EQUAL(i.source(),expected[counter++]);
        ASSERT_SUCCESS( (*i).at_pointer("/o/2").get(x) );
        ASSERT_EQUAL(x,2);
        ++i;

        ASSERT_EQUAL(i.source(),expected[counter++]);
        ASSERT_SUCCESS( (*i).at_pointer("/2").get(x) );
        ASSERT_EQUAL(x,3);
        ++i;

        if (i != stream.end()) { return false; }

        TEST_SUCCEED();
    }

    bool simple_document_iteration_advance() {
        TEST_START();
        auto json = R"([1,[1,2]] {"a":1,"b":2} {"o":{"1":1,"2":2}} [1,2,3])"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        std::string_view expected[4] = {"[1,[1,2]]", "{\"a\":1,\"b\":2}", "{\"o\":{\"1\":1,\"2\":2}}", "[1,2,3]"};
        auto iter = stream.begin();
        for (auto i = 0; i < 4; i++) {
            auto doc = *iter;
            std::string_view view;
            ASSERT_SUCCESS(to_json_string(doc).get(view));
            ASSERT_EQUAL(view, expected[i]);
            std::advance(iter, 1);
        }
        TEST_SUCCEED();
    }

    bool skipbom() {
        TEST_START();
        auto json = "\xEF\xBB\xBF[1,[1,2]] {\"a\":1,\"b\":2} {\"o\":{\"1\":1,\"2\":2}} [1,2,3]"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        std::string_view expected[4] = {"[1,[1,2]]", "{\"a\":1,\"b\":2}", "{\"o\":{\"1\":1,\"2\":2}}", "[1,2,3]"};
        size_t counter{0};
        auto i = stream.begin();
        int64_t x;

        ASSERT_EQUAL(i.source(),expected[counter++]);
        ASSERT_SUCCESS( (*i).at_pointer("/1/1").get(x) );
        ASSERT_EQUAL(x,2);
        ++i;

        ASSERT_EQUAL(i.source(),expected[counter++]);
        simdjson_result<ondemand::document_reference> xxx = *i;
        ASSERT_SUCCESS( xxx.find_field("a").get(x) );
        ASSERT_EQUAL(x,1);
        ++i;

        ASSERT_EQUAL(i.source(),expected[counter++]);
        ASSERT_SUCCESS( (*i).at_pointer("/o/2").get(x) );
        ASSERT_EQUAL(x,2);
        ++i;

        ASSERT_EQUAL(i.source(),expected[counter++]);
        ASSERT_SUCCESS( (*i).at_pointer("/2").get(x) );
        ASSERT_EQUAL(x,3);
        ++i;

        if (i != stream.end()) { return false; }

        TEST_SUCCEED();
    }

    bool atoms_json() {
        TEST_START();
        auto json = R"(5 true 20.3 "string" )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));

        std::string_view expected[4] = {"5", "true", "20.3", "\"string\""};
        size_t counter{0};
        for (auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_EQUAL(i.source(), expected[counter++]);
        }
        ASSERT_EQUAL(counter,4);
        TEST_SUCCEED();
    }

    bool doc_index() {
        TEST_START();
        auto json = R"({"z":5}  {"1":1,"2":2,"4":4} [7,  10,   9]  [15,  11,   12, 13]  [154,  110,   112, 1311])"_padded;
        std::string_view expected[5] = {R"({"z":5})",R"({"1":1,"2":2,"4":4})","[7,  10,   9]","[15,  11,   12, 13]","[154,  110,   112, 1311]"};
        size_t expected_indexes[5] = {0, 9, 29, 44, 65};

        ondemand::parser parser;
        ondemand::document_stream stream;
        size_t counter{0};
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_TRUE(counter < 5);
            ASSERT_EQUAL(i.current_index(), expected_indexes[counter]);
            ASSERT_EQUAL(i.source(), expected[counter]);
            counter++;
        }
        ASSERT_EQUAL(counter, 5);
        TEST_SUCCEED();
    }

    bool doc_index_multiple_batches() {
        TEST_START();
        auto json = R"({"z":5}  {"1":1,"2":2,"4":4} [7,  10,   9]  [15,  11,   12, 13]  [154,  110,   112, 1311])"_padded;
        std::string_view expected[5] = {R"({"z":5})",R"({"1":1,"2":2,"4":4})","[7,  10,   9]","[15,  11,   12, 13]","[154,  110,   112, 1311]"};
        size_t expected_indexes[5] = {0, 9, 29, 44, 65};

        ondemand::parser parser;
        ondemand::document_stream stream;
        size_t counter{0};
        ASSERT_SUCCESS(parser.iterate_many(json,32).get(stream));
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_TRUE(counter < 5);
            ASSERT_EQUAL(i.current_index(), expected_indexes[counter]);
            ASSERT_EQUAL(i.source(), expected[counter]);
            counter++;
        }
        ASSERT_EQUAL(counter, 5);
        TEST_SUCCEED();
    }

    bool source_test() {
        TEST_START();
        auto json = R"([1,[1,2]]     {"a":1,"b":2}      {"o":{"1":1,"2":2}}   [1,2,3] )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        std::string_view expected[4] = {"[1,[1,2]]", "{\"a\":1,\"b\":2}", "{\"o\":{\"1\":1,\"2\":2}}", "[1,2,3]"};
        size_t counter{0};
        for (auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_EQUAL(i.source(), expected[counter++]);
        }
        ASSERT_EQUAL(counter,4);
        TEST_SUCCEED();
    }

    // source() must not depend on how much of the document was consumed,
    // so that current_index() + source().size() gives the end of the document.
    bool source_after_partial_read() {
        TEST_START();
        auto json = R"({"id":0,"a":[1,{"k":",]}"}]},{"id":1,"a":[2]},12,{"id":2,"s":"trunc)"_padded;
        std::string_view expected[3] = {R"({"id":0,"a":[1,{"k":",]}"}]})", R"({"id":1,"a":[2]})", "12"};
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json, json.size(), stream_format::comma_delimited).get(stream));
        size_t counter{0};
        size_t end_of_last{0};
        for (auto i = stream.begin(); i != stream.end(); ++i) {
            auto doc = *i;
            if (counter < 2) {
                int64_t id;
                ASSERT_SUCCESS(doc["id"].get_int64().get(id));
                ASSERT_EQUAL(id, int64_t(counter));
            } else {
                int64_t v;
                ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, 12);
            }
            ASSERT_EQUAL(i.source(), expected[counter]);
            end_of_last = i.current_index() + i.source().size();
            counter++;
        }
        ASSERT_EQUAL(counter, 3);
        ASSERT_EQUAL(end_of_last, std::string_view(json.data(), json.size()).find(R"(,{"id":2)"));
        TEST_SUCCEED();
    }

    // source() must not crash when the stream is in an error state.
    bool source_on_capacity_error() {
        TEST_START();
        std::string json_str = "[";
        for (int i = 0; i < 100; i++) { json_str += R"({"a":"xxxxxxxxxxxxxxxxxxxx"},)"; }
        padded_string json(json_str);
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json, 1024, stream_format::comma_delimited).get(stream));
        size_t counter{0};
        for (auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_ERROR(i.error(), CAPACITY);
            ASSERT_EQUAL(i.source(), std::string_view(json.data(), json.size()));
            counter++;
            break;
        }
        ASSERT_EQUAL(counter, 1);
        TEST_SUCCEED();
    }

    // The padding may contain anything: a ':' right after the last string
    // document must not be mistaken for the separator of a key.
    bool string_document_with_colon_in_padding() {
        TEST_START();
        const std::string inputs[] = {R"("abc",{"id")", R"("abc" {"id")", R"("abc")"};
        for (const std::string &input : inputs) {
            std::vector<char> buffer(input.begin(), input.end());
            buffer.resize(input.size() + SIMDJSON_PADDING, ':');
            ondemand::parser parser;
            ondemand::document_stream stream;
            auto format = input.find(',') != std::string::npos ? stream_format::comma_delimited : stream_format::whitespace_delimited;
            ASSERT_SUCCESS(parser.iterate_many(padded_string_view(buffer.data(), input.size(), buffer.size()), 1 << 20, format).get(stream));
            size_t counter{0};
            for (auto i = stream.begin(); i != stream.end(); ++i) {
                ASSERT_SUCCESS(i.error());
                ASSERT_EQUAL(i.source(), R"("abc")");
                counter++;
            }
            ASSERT_EQUAL(counter, 1);
        }
        TEST_SUCCEED();
    }

    // An invalid last document that is never closed ("[1 2") must not have
    // its source() run past the end of the input, whatever the padding holds.
    bool source_of_unclosed_last_document() {
        TEST_START();
        const std::string input = "[1] [1 2";
        for (char pad : {'\0', ']'}) {
            std::vector<char> buffer(input.begin(), input.end());
            buffer.resize(input.size() + SIMDJSON_PADDING, pad);
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS(parser.iterate_many(padded_string_view(buffer.data(), input.size(), buffer.size())).get(stream));
            auto i = stream.begin();
            ASSERT_TRUE(i != stream.end());
            ASSERT_EQUAL(i.source(), "[1]");
            ++i;
            ASSERT_TRUE(i != stream.end());
            ASSERT_EQUAL(i.source(), "[1 2");
            ASSERT_TRUE(i.current_index() + i.source().size() <= input.size());
        }
        TEST_SUCCEED();
    }

    bool truncated() {
        TEST_START();
        // The last JSON document is intentionally truncated.
        auto json = R"([1,2,3]  {"1":1,"2":3,"4":4} [1,2  )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));

        size_t counter{0};
        for (auto i = stream.begin(); i != stream.end(); ++i) {
            counter++;
        }
        size_t truncated = stream.truncated_bytes();
        ASSERT_EQUAL(truncated, 6);
        ASSERT_EQUAL(counter,2);
        TEST_SUCCEED();
    }

    // Issue 2887: an empty input must report zero truncated bytes, even when
    // the parser was previously used on a stream with a truncated tail.
    bool truncated_empty_stream_reused_parser() {
        TEST_START();
        ondemand::parser parser;
        auto truncated_json = R"({"a":1} {"b":2} {"c":)"_padded;
        const std::pair<padded_string, stream_format> empty_inputs[] = {
            {""_padded, stream_format::whitespace_delimited},
            {""_padded, stream_format::newline_delimited},
            {""_padded, stream_format::json_sequence},
            {""_padded, stream_format::comma_delimited},
            {"[]"_padded, stream_format::comma_delimited_array},
            {"\xEF\xBB\xBF"_padded, stream_format::whitespace_delimited},
        };
        for (const auto &input : empty_inputs) {
            ondemand::document_stream stream;
            ASSERT_SUCCESS(parser.iterate_many(truncated_json).get(stream));
            size_t counter{0};
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); counter++; }
            ASSERT_EQUAL(counter, 2);
            ASSERT_EQUAL(stream.truncated_bytes(), 5);

            ASSERT_SUCCESS(parser.iterate_many(input.first, ondemand::DEFAULT_BATCH_SIZE, input.second).get(stream));
            counter = 0;
            for (auto doc : stream) { (void)doc; counter++; }
            ASSERT_EQUAL(counter, 0);
            ASSERT_EQUAL(stream.truncated_bytes(), 0);
        }
        TEST_SUCCEED();
    }

    bool truncated_complete_docs() {
        TEST_START();
        auto json = R"([1,2,3]  {"1":1,"2":3,"4":4} [1,2]  )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));

        size_t counter{0};
        for (auto i = stream.begin(); i != stream.end(); ++i) {
            counter++;
        }
        size_t truncated = stream.truncated_bytes();
        ASSERT_EQUAL(truncated, 0);
        ASSERT_EQUAL(counter,3);
        TEST_SUCCEED();
    }

    // truncated_bytes() must also be right for the formats whose stage-1 filter
    // compacts the structural index in place (json_sequence and comma_delimited).
    bool truncated_bytes_filtered_formats() {
        TEST_START();
        struct case_t { stream_format format; std::string json; size_t batch_size; size_t docs; size_t truncated; };
        const std::vector<case_t> cases = {
            {stream_format::json_sequence, "\x1e{\"a\":1}\n\x1e[2]\n", 1000000, 2, 0},
            {stream_format::json_sequence, "\x1e{\"a\":1}\n\x1e[2]", 1000000, 2, 0},
            {stream_format::json_sequence, "\x1e{\"a\":1}\n", 1000000, 1, 0},
            {stream_format::json_sequence, "\x1e{\"a\":1}", 1000000, 1, 0},
            {stream_format::json_sequence, "\x1e{\"a\":1}\n\x1e" "4\n", 1000000, 2, 0},
            {stream_format::json_sequence, "\x1e" "3\n\x1e" "4\n", 1000000, 2, 0},
            {stream_format::json_sequence, "\x1e{\"a\":1}\n\x1e{\"b\":2}\n\x1e{\"c\":3}\n\x1e[1,2,3,4]\n", 32, 4, 0},
            {stream_format::comma_delimited, "{\"a\":1},{\"b\":2}", 1000000, 2, 0},
            {stream_format::comma_delimited, "1,2,3", 1000000, 3, 0},
            {stream_format::comma_delimited, "{\"a\":1}", 1000000, 1, 0},
            {stream_format::comma_delimited, "{\"a\":1},{\"b\":2},{\"c\":3},[1,2,3,4],5,6", 32, 6, 0},
            {stream_format::comma_delimited, "{\"a\":1},{\"b\":", 1000000, 1, 5},
            {stream_format::comma_delimited, "1,2,\"abc", 1000000, 2, 4},
            {stream_format::json_sequence, "\x1e" "1\n\x1e" "2\n\x1e \"abc", 1000000, 2, 4},
            {stream_format::comma_delimited_array, "[{\"a\":1},{\"b\":2},3]", 1000000, 3, 0},
        };
        for (const auto &c : cases) {
            padded_string json(c.json);
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS(parser.iterate_many(json, c.batch_size, c.format).get(stream));
            size_t counter{0};
            for (auto i = stream.begin(); i != stream.end(); ++i) {
                ASSERT_SUCCESS((*i).error());
                counter++;
            }
            ASSERT_EQUAL(counter, c.docs);
            ASSERT_EQUAL(stream.truncated_bytes(), c.truncated);
            dom::parser dparser;
            dom::document_stream dstream;
            ASSERT_SUCCESS(dparser.parse_many(json, c.batch_size, c.format).get(dstream));
            counter = 0;
            for (auto doc : dstream) {
                ASSERT_SUCCESS(doc.error());
                counter++;
            }
            ASSERT_EQUAL(counter, c.docs);
            ASSERT_EQUAL(dstream.truncated_bytes(), c.truncated);
        }
        TEST_SUCCEED();
    }

    // In RFC 7464 form a string record starts right after its RS ("\x1e\"abc\"\n").
    // A batch that ends inside such a string must stop before its RS.
    bool json_sequence_string_record_at_batch_end() {
        TEST_START();
        struct case_t { std::string json; size_t batch_size; size_t docs; size_t truncated; };
        const std::vector<case_t> cases = {
            {"\x1e[1,2,3,4,5,6,7,8]\n\x1e\"abcdefghij\"\n", 24, 2, 0},
            {"\x1e[1,2,3,4,5,6,7,8]\n\x1e\x1e\"abcdefghij\"\n", 24, 2, 0},
            {"\x1e" "1\n\x1e" "2\n\x1e\"abc", 1000000, 2, 4},
        };
        for (const auto &c : cases) {
            padded_string json(c.json);
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS(parser.iterate_many(json, c.batch_size, stream_format::json_sequence).get(stream));
            size_t counter{0};
            for (auto i = stream.begin(); i != stream.end(); ++i) {
                ASSERT_SUCCESS((*i).error());
                counter++;
            }
            ASSERT_EQUAL(counter, c.docs);
            ASSERT_EQUAL(stream.truncated_bytes(), c.truncated);
            dom::parser dparser;
            dom::document_stream dstream;
            ASSERT_SUCCESS(dparser.parse_many(json, c.batch_size, stream_format::json_sequence).get(dstream));
            counter = 0;
            for (auto doc : dstream) {
                ASSERT_SUCCESS(doc.error());
                counter++;
            }
            ASSERT_EQUAL(counter, c.docs);
            ASSERT_EQUAL(dstream.truncated_bytes(), c.truncated);
        }
        TEST_SUCCEED();
    }

    // A comma_delimited batch that ends inside a string stops before it. When
    // the last document left in the batch is a scalar after two others, it
    // used to read as an empty token: get_int64() returned INCORRECT_TYPE.
    bool comma_delimited_scalar_before_string_at_batch_end() {
        TEST_START();
        struct case_t { std::string json; size_t min_batch_size; int64_t numbers[3]; };
        const std::vector<case_t> cases = {
            {"101,102,103,\"abcdefghijklmnopqrstuvwxyz\"", 32, {101, 102, 103}},
            {"[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15],102,103,\"abcdefghijklmnopqrstuvwxyz\"", 38, {0, 102, 103}},
        };
        for (const auto &c : cases) {
            padded_string json(c.json);
            for (size_t batch_size = c.min_batch_size; batch_size <= json.size(); batch_size++) {
                ondemand::parser parser;
                ondemand::document_stream stream;
                ASSERT_SUCCESS(parser.iterate_many(json, batch_size, stream_format::comma_delimited).get(stream));
                size_t counter{0};
                for (auto i = stream.begin(); i != stream.end(); ++i) {
                    ASSERT_TRUE(counter < 4);
                    auto doc = *i;
                    if (counter == 3) {
                        std::string_view s;
                        ASSERT_SUCCESS(doc.get_string().get(s));
                        ASSERT_EQUAL(s, "abcdefghijklmnopqrstuvwxyz");
                    } else if (c.numbers[counter] != 0) {
                        int64_t v;
                        ASSERT_SUCCESS(doc.get_int64().get(v));
                        ASSERT_EQUAL(v, c.numbers[counter]);
                    } else {
                        size_t count;
                        ASSERT_SUCCESS(doc.count_elements().get(count));
                        ASSERT_EQUAL(count, 15);
                    }
                    counter++;
                }
                ASSERT_EQUAL(counter, 4);
            }
        }
        TEST_SUCCEED();
    }

    bool truncated_unclosed_string() {
        TEST_START();
        // The last JSON document is intentionally truncated.
        auto json = R"([1,2,3]  {"1":1,"2":3,"4":4} "intentionally unclosed string  )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        // We use a window of json.size() though any large value would do.
        ASSERT_SUCCESS( parser.iterate_many(json).get(stream) );
        size_t counter{0};
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            counter++;
        }
        size_t truncated = stream.truncated_bytes();
        ASSERT_EQUAL(counter,2);
        ASSERT_EQUAL(truncated,32);
        TEST_SUCCEED();
    }

    bool truncated_unclosed_string_in_object() {
        // The last JSON document is intentionally truncated.
        auto json = R"([1,2,3]  {"1":1,"2":3,"4":4} {"key":"intentionally unclosed string  )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(json).get(stream) );
        size_t counter{0};
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            counter++;
        }
        size_t truncated = stream.truncated_bytes();
        ASSERT_EQUAL(counter,2);
        ASSERT_EQUAL(truncated,39);
        TEST_SUCCEED();
    }

    // A finished document at the end of a batch is part of this batch. The
    // first byte of the next batch is not one of its tokens, even when that
    // byte is ',', ':', ']' or '}'.
    bool complete_document_before_next_batch_punctuation() {
        TEST_START();
        std::string json = R"({"k":"abcdefghijklmno"})";
        while (json.size() < 32) { json.push_back(' '); }
        json += R"(,{"z":2})";
        const padded_string input(json);
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(input, 32).get(stream) );
        auto i = stream.begin();
        ASSERT_TRUE( i != stream.end() );
        ondemand::document_reference first;
        ASSERT_SUCCESS( (*i).get(first) );
        std::string_view key;
        ASSERT_SUCCESS( first["k"].get_string().get(key) );
        ASSERT_EQUAL( key, "abcdefghijklmno" );
        TEST_SUCCEED();
    }

    // A batch that stops before the end of the input ends its structural indexes
    // with the start of the next batch, which can be a string that does not close
    // within the batch. An invalid document whose brackets balance but which ends
    // with a ',' must not let On-Demand read that string: stage 1 leaves the
    // document to the next batch, where it is reported as TAPE_ERROR.
    //
    // Stage 1 of the fallback implementation has its own copy of this logic: we
    // check every implementation that the system supports.
    bool unfinished_document_at_batch_end() {
        TEST_START();
        const implementation *active = get_active_implementation();
        for (const implementation *impl : get_available_implementations()) {
            if (!impl->supported_by_runtime_system()) { continue; }
            get_active_implementation() = impl;
            std::cout << "    " << impl->name() << std::endl;
            for (stream_format format : {stream_format::whitespace_delimited, stream_format::newline_delimited}) {
                for (const char *doc : {"[,1],", "{\"a\":,1},"}) {
                    padded_string json("[1] " + std::string(doc) + "\"" + std::string(40, 'x'));
                    ondemand::parser parser;
                    ondemand::document_stream stream;
                    ASSERT_SUCCESS( parser.iterate_many(json, 32, format).get(stream) );
                    auto i = stream.begin();
                    ASSERT_TRUE( i != stream.end() );
                    ondemand::document_reference first;
                    ASSERT_SUCCESS( (*i).get(first) );
                    int64_t x;
                    ASSERT_SUCCESS( first.at(0).get_int64().get(x) );
                    ASSERT_EQUAL( x, 1 );
                    ++i;
                    ASSERT_TRUE( i != stream.end() );
                    ondemand::document_reference second;
                    ASSERT_ERROR( (*i).get(second), TAPE_ERROR );
                }
            }
        }
        get_active_implementation() = active;
        TEST_SUCCEED();
    }

    // In a JSON text sequence, the next batch starts at an RS. An invalid last
    // document may make On-Demand skip that RS as a value: what follows must not
    // be the next record, here a string that does not close within the batch.
    bool json_sequence_unfinished_document_at_batch_end() {
        TEST_START();
        const implementation *active = get_active_implementation();
        for (const implementation *impl : get_available_implementations()) {
            if (!impl->supported_by_runtime_system()) { continue; }
            get_active_implementation() = impl;
            std::cout << "    " << impl->name() << std::endl;
            padded_string json("\x1e [\x1etrue\"a\",\"" + std::string(63, 'x'));
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS( parser.iterate_many(json, 9, stream_format::json_sequence).get(stream) );
            size_t count = 0;
            for (auto doc : stream) {
                if (++count > 2) { break; }
                ondemand::array array;
                if (doc.get_array().get(array)) { continue; }
                for (auto element : array) {
                    std::string_view s;
                    ASSERT_TRUE( element.get_string().get(s) != SUCCESS );
                }
            }
        }
        get_active_implementation() = active;
        TEST_SUCCEED();
    }

    // The padding is digits and must not be parsed as part of the cut record.
    bool json_sequence_truncated_last_record() {
        TEST_START();
        const std::string json("\x1e[5]\n\x1e[1");
        std::vector<char> buffer(json.begin(), json.end());
        buffer.resize(json.size() + SIMDJSON_PADDING, '0');
        padded_string_view input(buffer.data(), json.size(), buffer.size());
        {
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS( parser.iterate_many(input, 1000, stream_format::json_sequence).get(stream) );
            auto i = stream.begin();
            ASSERT_TRUE( i != stream.end() );
            ondemand::document_reference doc;
            ASSERT_SUCCESS( (*i).get(doc) );
            int64_t x;
            ASSERT_SUCCESS( doc.at(0).get_int64().get(x) );
            ASSERT_EQUAL( x, 5 );
            ++i;
            ASSERT_TRUE( i == stream.end() );
            ASSERT_EQUAL( stream.truncated_bytes(), 2 );
        }
        {
            dom::parser parser;
            dom::document_stream stream;
            ASSERT_SUCCESS( parser.parse_many(input, 1000, stream_format::json_sequence).get(stream) );
            auto i = stream.begin();
            ASSERT_TRUE( i != stream.end() );
            int64_t x;
            ASSERT_SUCCESS( (*i).at(0).get_int64().get(x) );
            ASSERT_EQUAL( x, 5 );
            ++i;
            ASSERT_FALSE( i != stream.end() );
            ASSERT_EQUAL( stream.truncated_bytes(), 2 );
        }
        TEST_SUCCEED();
    }

    // Visit every value, as an application dumping a document would, carrying on
    // after errors, and tell whether an error was found.
    void walk_ignoring_errors(ondemand::value v, int depth, bool &error_found) {
        if (depth > 16) { return; }
        ondemand::json_type t;
        if (v.type().get(t)) { error_found = true; return; }
        switch (t) {
            case ondemand::json_type::array: {
                ondemand::array a;
                if (v.get_array().get(a)) { error_found = true; return; }
                for (auto element : a) {
                    ondemand::value child;
                    if (element.get(child)) { error_found = true; continue; }
                    walk_ignoring_errors(child, depth + 1, error_found);
                }
                break;
            }
            case ondemand::json_type::object: {
                ondemand::object o;
                if (v.get_object().get(o)) { error_found = true; return; }
                for (auto field : o) {
                    std::string_view key;
                    if (field.unescaped_key().get(key)) { error_found = true; continue; }
                    ondemand::value child;
                    if (field.value().get(child)) { error_found = true; continue; }
                    walk_ignoring_errors(child, depth + 1, error_found);
                }
                break;
            }
            case ondemand::json_type::string: {
                std::string_view s;
                if (v.get_string().get(s)) { error_found = true; }
                break;
            }
            case ondemand::json_type::number: {
                double d;
                if (v.get_double().get(d)) { error_found = true; }
                break;
            }
            case ondemand::json_type::boolean: {
                bool b;
                if (v.get_bool().get(b)) { error_found = true; }
                break;
            }
            default: {
                bool is_null;
                if (v.is_null().get(is_null)) { error_found = true; }
                break;
            }
        }
    }

    // Invalid documents with unbalanced brackets at the end of a batch. Walking
    // them used to step past the last structural index of the batch, into index
    // slots that do not belong to it: by starting an array on the first token
    // of the next batch (whitespace and newline-delimited streams), or by
    // reading a value or skipping a token past the end (JSON text sequence).
    // Stage 1 ends each batch between two documents; the invalid input must be
    // reported, as an error or as truncated bytes.
    bool unbalanced_document_at_batch_end() {
        TEST_START();
        const char a[] = "[,+,,,,,,[,,,,,,],],],[,,,,,,],],]],],],]]][,,]]][,,,,,,,[,,],],[,,,,,,],],]]],]]],]]]";
        const char b[] = "[,+,,,,,,[,,,,,,],,]],[,,,,,,],],]],],],]]][,,,,,,,[,,,,,\x00\x11,],],[,,,,,,],],]]],]]],]]]";
        const char c[] = "\n:]+1\n{]]\"a\"]: ,,:: ] ]\n]\x1e \x1e\x1e],}\x1e,,}\x1e[\x1e],[";
        struct stream_case { std::string input; stream_format format; size_t batch_size; };
        const std::vector<stream_case> cases = {
            { std::string(a, sizeof(a) - 1), stream_format::whitespace_delimited, 64 },
            { std::string(a, sizeof(a) - 1), stream_format::newline_delimited, 64 },
            { std::string(b, sizeof(b) - 1), stream_format::whitespace_delimited, 64 },
            { std::string(b, sizeof(b) - 1), stream_format::newline_delimited, 64 },
            { std::string(c, sizeof(c) - 1), stream_format::json_sequence, 41 },
        };
        for (const stream_case &test : cases) {
            padded_string json(test.input);
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS( parser.iterate_many(json, test.batch_size, test.format).get(stream) );
            bool error_found = false;
            size_t count = 0;
            for (auto i = stream.begin(); i != stream.end(); ++i) {
                if (++count > 100) { break; }
                ondemand::document_reference doc;
                if ((*i).get(doc)) { error_found = true; continue; }
                ondemand::value v;
                if (doc.get_value().get(v)) { error_found = true; continue; }
                walk_ignoring_errors(v, 0, error_found);
            }
            ASSERT_TRUE( error_found || stream.truncated_bytes() > 0 );
        }
        TEST_SUCCEED();
    }

    // Appends the arrays, strings and integers of v to out, carrying on after
    // errors as an application dumping a document would; returns the first error.
    error_code append_values(ondemand::value v, std::string &out) {
        ondemand::json_type t;
        error_code error = v.type().get(t);
        if (error) { return error; }
        if (t == ondemand::json_type::array) {
            ondemand::array a;
            if ((error = v.get_array().get(a))) { return error; }
            out += '[';
            for (auto element : a) {
                if (out.back() != '[') { out += ','; }
                ondemand::value child;
                error_code e = element.get(child);
                if (!e) { e = append_values(child, out); }
                if (e && !error) { error = e; }
            }
            out += ']';
            return error;
        }
        std::string_view s;
        if (t == ondemand::json_type::string) {
            if (!(error = v.get_string().get(s))) { out.append(s.data(), s.size()); }
            return error;
        }
        int64_t x;
        if (!(error = v.get_int64().get(x))) { out += std::to_string(x); }
        return error;
    }

    // The On-Demand counterpart of stream_does_not_read_past_batch in
    // tests/dom/document_stream_tests.cpp. Stage 1 may keep an invalid document
    // such as `[2` (before a truncated `[["`) at the end of a batch, followed by
    // a byte that is not part of the input: the `]` that comma_delimited_array
    // strips, or padding. With `]`, it was read as `[2]`; with `,`, the walk went
    // on into stale indexes and read a string past the padding, into a secret
    // we put right after it. `[1,]` and `[1,"x":2]` do the same once On-Demand
    // skips their invalid element.
    bool stream_does_not_read_past_batch() {
        TEST_START();
        const std::string secret = "SECRET-api-key-0123456789\"";
        std::string ws_prefix, comma_prefix, rs_prefix;
        for (int i = 0; i < 100; i++) { ws_prefix += "[0] "; comma_prefix += "[0],"; rs_prefix += "\x1e[0]\n"; }
        struct test_case { std::string input; char next_byte; stream_format format; };
        const test_case cases[] = {
            {R"([[2[["])", '\0', stream_format::comma_delimited_array},
            {"[" + comma_prefix + R"([2[["])", '\0', stream_format::comma_delimited_array},
            {R"([2[[")", ']', stream_format::whitespace_delimited},
            {ws_prefix + R"([2[[")", ']', stream_format::whitespace_delimited},
            {R"([2[[")", ',', stream_format::whitespace_delimited},
            {ws_prefix + R"([2[[")", ',', stream_format::whitespace_delimited},
            {"\x1e" R"([2[[")", ']', stream_format::json_sequence},
            {rs_prefix + "\x1e" R"([2[[")", ']', stream_format::json_sequence},
            {R"([2[[")", ']', stream_format::comma_delimited},
            {comma_prefix + R"([2[[")", ']', stream_format::comma_delimited},
            {R"([2[[")", ',', stream_format::comma_delimited},
            {comma_prefix + R"([2[[")", ',', stream_format::comma_delimited},
#if !SIMDJSON_ALLOW_TRAILING_COMMAS
            {R"([1,] "a)", ',', stream_format::whitespace_delimited},
#endif
            {R"([1,"x":2] "a)", ',', stream_format::whitespace_delimited}, // read with at(2)
        };
        for (const auto &c : cases) {
            const bool use_at = c.input[3] == '"';
            for (size_t batch_size : {size_t(1000000), size_t(64)}) {
                // The input, then padding that starts with next_byte, then the secret.
                std::string buffer = c.input + c.next_byte + std::string(SIMDJSON_PADDING - 1, '\0') + secret;
                padded_string_view view(buffer.data(), c.input.size(), c.input.size() + SIMDJSON_PADDING);
                ondemand::parser parser;
                ondemand::document_stream stream;
                ASSERT_SUCCESS( parser.iterate_many(view, batch_size, c.format).get(stream) );
                bool got_error = false;
                for (auto doc : stream) {
                    std::string text;
                    ondemand::value value;
                    ondemand::array array;
                    std::string_view s;
                    auto error = use_at ? doc.get_array().get(array) : doc.get_value().get(value);
                    if (!error) { error = use_at ? array.at(2).get_string().get(s) : append_values(value, text); }
                    text.append(s.data(), s.size());
                    if (text.find("SECRET") != std::string::npos) {
                        std::cerr << c.input << " (batch size " << batch_size << "): read past the padding" << std::endl;
                        return false;
                    }
                    if (error) { got_error = true; continue; }
                    if (text != "[0]") {
                        std::cerr << c.input << " (batch size " << batch_size << "): unexpected document " << text << std::endl;
                        return false;
                    }
                }
                ASSERT_TRUE( got_error );
            }
        }
        TEST_SUCCEED();
    }

    bool small_window() {
        TEST_START();
        std::vector<char> input;
        input.push_back('[');
        for(size_t i = 1; i < 1024; i++) {
            input.push_back('1');
            input.push_back(i < 1023 ? ',' : ']');
        }
        auto json = simdjson::padded_string(input.data(),input.size());
        ondemand::parser parser;
        size_t window_size{1024}; // deliberately too small
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(json, window_size).get(stream) );
        auto i = stream.begin();
        ASSERT_ERROR(i.error(), CAPACITY);
        ASSERT_EQUAL(stream.truncated_bytes(), json.length());
        TEST_SUCCEED();
    }

    bool large_window() {
        TEST_START();
    #if SIZE_MAX > 17179869184
        auto json = R"({"error":[],"result":{"token":"xxx"}}{"error":[],"result":{"token":"xxx"}})"_padded;
        ondemand::parser parser;
        uint64_t window_size{17179869184}; // deliberately too big
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(json, size_t(window_size)).get(stream) );
        auto i = stream.begin();
        ASSERT_ERROR(i.error(),CAPACITY);
    #endif
        TEST_SUCCEED();
    }

    bool whitespace_only_middle_batch() {
        TEST_START();
        // With batch_size 32, the second batch is nothing but spaces: stage 1
        // reports EMPTY for it and the stream must still go on to [2] [3] [4].
        const std::string json = "[1]" + std::string(61, ' ') + "[2] [3] [4]";
        const padded_string input(json);
        size_t count{0};
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(input, 32).get(stream));
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_SUCCESS(i.error());
            ASSERT_EQUAL(i.current_index(), count == 0 ? 0 : 60 + 4 * count);
            count++;
        }
        ASSERT_EQUAL(count, 4);
        ASSERT_EQUAL(stream.truncated_bytes(), 0);
        TEST_SUCCEED();
    }
    // With batch_size 32, the second batch starts with white space and cuts a
    // 26-byte string. The string fits in a batch that starts at its quote, as
    // an array would: this is not a CAPACITY error. The fallback has its own
    // stage 1, so we check every implementation that the system supports.
    bool white_space_before_string_cut_by_batch() {
        TEST_START();
        std::string json = "\"a\"";
        json.append(40, ' ').append("\"").append(24, 'x').append("\" \"b\"");
        const padded_string input(json);
        const size_t expected_index[] = {0, 43, 70};
        const std::string expected_value[] = {"a", std::string(24, 'x'), "b"};
        const implementation *active = get_active_implementation();
        for (const implementation *impl : get_available_implementations()) {
            if (!impl->supported_by_runtime_system()) { continue; }
            get_active_implementation() = impl;
            std::cout << "    " << impl->name() << std::endl;
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS(parser.iterate_many(input, 32).get(stream));
            size_t count{0};
            for (auto i = stream.begin(); i != stream.end(); ++i) {
                ASSERT_TRUE(count < 3);
                std::string_view value;
                ASSERT_SUCCESS((*i).get_string().get(value));
                ASSERT_EQUAL(value, expected_value[count]);
                ASSERT_EQUAL(i.current_index(), expected_index[count]);
                count++;
            }
            ASSERT_EQUAL(count, 3);
            ASSERT_EQUAL(stream.truncated_bytes(), 0);
        }
        get_active_implementation() = active;
        TEST_SUCCEED();
    }
    bool white_space_before_document_cut_by_comma_delimited_batch() {
        TEST_START();
        std::string quoted = "\"";
        quoted.append(24, 'x').append("\"");
        const std::string cut[] = {quoted, "[1,2,3,4,5,6,7,8,9,10,11]"};
        for (const std::string &doc : cut) {
            std::string json = "\"a\",";
            json.append(40, ' ').append(doc).append(", \"b\"");
            const padded_string input(json);
            const implementation *active = get_active_implementation();
            for (const implementation *impl : get_available_implementations()) {
                if (!impl->supported_by_runtime_system()) { continue; }
                get_active_implementation() = impl;
                std::cout << "    " << impl->name() << std::endl;
                ondemand::parser parser;
                ondemand::document_stream stream;
                ASSERT_SUCCESS(parser.iterate_many(input, 32, stream_format::comma_delimited).get(stream));
                size_t count{0};
                for (auto i = stream.begin(); i != stream.end(); ++i) {
                    ASSERT_TRUE(count < 3);
                    std::string_view raw;
                    ASSERT_SUCCESS((*i).raw_json().get(raw));
                    if (count == 1) {
                        ASSERT_EQUAL(i.current_index(), 44);
                        ASSERT_EQUAL(raw, doc);
                    }
                    count++;
                }
                ASSERT_EQUAL(count, 3);
            }
            get_active_implementation() = active;
        }
        TEST_SUCCEED();
    }
    bool commas_only_batch_before_string_cut_by_comma_delimited_batch() {
        TEST_START();
        std::string json = ",";
        json.append(29, ' ').append("\" [1, 2, 3], aaaaa, \" , 42");
        const padded_string input(json);
        const implementation *active = get_active_implementation();
        for (const implementation *impl : get_available_implementations()) {
            if (!impl->supported_by_runtime_system()) { continue; }
            get_active_implementation() = impl;
            std::cout << "    " << impl->name() << std::endl;
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS(parser.iterate_many(input, 32, stream_format::comma_delimited).get(stream));
            size_t count{0};
            for (auto i = stream.begin(); i != stream.end(); ++i) {
                ASSERT_TRUE(count < 2);
                if (count == 0) {
                    std::string_view str;
                    ASSERT_SUCCESS((*i).get_string().get(str));
                    ASSERT_EQUAL(str, " [1, 2, 3], aaaaa, ");
                } else {
                    int64_t number;
                    ASSERT_SUCCESS((*i).get_int64().get(number));
                    ASSERT_EQUAL(number, 42);
                }
                count++;
            }
            ASSERT_EQUAL(count, 2);
        }
        get_active_implementation() = active;
        TEST_SUCCEED();
    }
    bool test_leading_spaces() {
        TEST_START();
        auto input = R"(                               [1,1] [1,2] [1,3]  [1,4] [1,5] [1,6] [1,7] [1,8] [1,9] [1,10] [1,11] [1,12] [1,13] [1,14] [1,15] )"_padded;;
        size_t count{0};
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(input, 32).get(stream));
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_SUCCESS(i.error());
            count++;
        }
        ASSERT_EQUAL(count,15);
        TEST_SUCCEED();
    }


    bool test_crazy_leading_spaces() {
        TEST_START();
        auto input = R"(                                                                                                                                                           [1,1] [1,2] [1,3]  [1,4] [1,5] [1,6] [1,7] [1,8] [1,9] [1,10] [1,11] [1,12] [1,13] [1,14] [1,15] )"_padded;;
        size_t count{0};
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(input, 32).get(stream));
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_SUCCESS(i.error());
            count++;
        }
        ASSERT_EQUAL(count,15);
        TEST_SUCCEED();
    }

    bool adversarial_single_document() {
        TEST_START();
        auto json = R"({"f[)"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        size_t count{0};
        for (auto doc : stream) {
            (void)doc;
            count++;
        }
        ASSERT_EQUAL(count,0);
        TEST_SUCCEED();
    }

    bool adversarial_single_document_array() {
        TEST_START();
        auto json = R"(["this is an unclosed string ])"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        size_t count{0};
        for (auto doc : stream) {
            (void)doc;
            count++;
        }
        ASSERT_EQUAL(count,0);
        TEST_SUCCEED();
    }

    bool document_stream_test() {
        TEST_START();
        fflush(NULL);
        const size_t n_records = 100;
        std::string data;
        std::vector<char> buf(1024);
        // Generating data
        for (size_t i = 0; i < n_records; ++i) {
            size_t n = snprintf(buf.data(),
                                buf.size(),
                            "{\"id\": %zu, \"name\": \"name%zu\", \"gender\": \"%s\", "
                            "\"ete\": {\"id\": %zu, \"name\": \"eventail%zu\"}}",
                            i, i, (i % 2) ? "homme" : "femme", i % 10, i % 10);
            if (n >= buf.size()) { abort(); }
            data += std::string(buf.data(), n);
        }

        for(size_t batch_size = 1000; batch_size < 2000; batch_size += (batch_size>1050?10:1)) {
            fflush(NULL);
            simdjson::padded_string str(data);
            ondemand::parser parser;
            ondemand::document_stream stream;
            size_t count{0};
            ASSERT_SUCCESS( parser.iterate_many(str, batch_size).get(stream) );
            for (auto doc : stream) {
                int64_t keyid{};
                ASSERT_SUCCESS( doc["id"].get(keyid) );
                ASSERT_EQUAL( keyid, int64_t(count) );

                count++;
            }
            ASSERT_EQUAL(count,n_records);
        }
        TEST_SUCCEED();
    }


    bool issue2137() {
        TEST_START();
        auto json = "true  {  "_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json).get(stream));
        for (auto doc: stream) {
            bool val{};
            ASSERT_SUCCESS(doc.get_bool().get(val));
            std::string_view raw_json;
            ASSERT_SUCCESS(doc.raw_json_token().get(raw_json));
            ASSERT_EQUAL(val, 1);
            std::string s(raw_json);
            ASSERT_EQUAL(s, "true  ");
        }
        size_t t = stream.truncated_bytes();
        ASSERT_EQUAL(3, t);
        TEST_SUCCEED();
    }

    bool issue1668() {
        TEST_START();
        auto json = R"([1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,97,98,99,100])"_padded;

        ondemand::parser odparser;
        ondemand::document_stream odstream;
        ASSERT_SUCCESS( odparser.iterate_many(json.data(), json.length(), 50).get(odstream) );
        for (auto doc: odstream) {
            ondemand::value val;
            ASSERT_ERROR(doc.at_pointer("/40").get(val), CAPACITY);
            ASSERT_EQUAL(odstream.truncated_bytes(), json.length());
        }
        TEST_SUCCEED();
    }

    bool issue1668_long() {
        TEST_START();
        auto json = R"([1,2,3,4,5] [1,2,3,4,5] [1,2,3,4,5] [1,2,3,4,5] [1,2,3,4,5] [1,2,3,4,5] [1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,97,98,99,100])"_padded;

        ondemand::parser odparser;
        ondemand::document_stream odstream;
        size_t counter{0};
        ASSERT_SUCCESS( odparser.iterate_many(json.data(), json.length(), 50).get(odstream) );
        for (auto doc: odstream) {
            if(counter < 6) {
                int64_t val{};
                ASSERT_SUCCESS(doc.at_pointer("/4").get(val));
                ASSERT_EQUAL(val, 5);
            } else {
                ondemand::value val;
                ASSERT_ERROR(doc.at_pointer("/4").get(val), CAPACITY);
                // We left 293 bytes unprocessed.
                ASSERT_EQUAL(odstream.truncated_bytes(), 293);
            }
            counter++;
        }
        TEST_SUCCEED();
    }

    bool document_stream_utf8_test() {
        TEST_START();
        fflush(NULL);
        const size_t n_records = 100;
        std::string data;
        std::vector<char> buf(1024);
        // Generating data
        for (size_t i = 0; i < n_records; ++i) {
        size_t n = snprintf(buf.data(),
                            buf.size(),
                        "{\"id\": %zu, \"name\": \"name%zu\", \"gender\": \"%s\", "
                        "\"\xC3\xA9t\xC3\xA9\": {\"id\": %zu, \"name\": \"\xC3\xA9ventail%zu\"}}",
                        i, i, (i % 2) ? "\xE2\xBA\x83" : "\xE2\xBA\x95", i % 10, i % 10);
        if (n >= buf.size()) { abort(); }
        data += std::string(buf.data(), n);
        }

        for(size_t batch_size = 1000; batch_size < 2000; batch_size += (batch_size>1050?10:1)) {
            fflush(NULL);
            simdjson::padded_string str(data);
            ondemand::parser parser;
            ondemand::document_stream stream;
            size_t count{0};
            ASSERT_SUCCESS( parser.iterate_many(str, batch_size).get(stream) );
            for (auto doc : stream) {
                int64_t keyid{};
                ASSERT_SUCCESS( doc["id"].get(keyid) );
                ASSERT_EQUAL( keyid, int64_t(count) );

                count++;
            }
            ASSERT_EQUAL( count, n_records )
        }
        TEST_SUCCEED();
    }

    // newline_delimited and json_sequence let next_document() jump to the
    // delimiter instead of walking the document. The shortcut is only taken
    // while the iterator is inside the document, so both a partial read and a
    // full read must give the same documents.
    bool delimited_partial_read() {
        TEST_START();
        auto nd = R"({"a":1,"b":2}
{"a":3,"b":4}
{"a":5,"b":6})"_padded;
        auto seq = "\x1E{\"a\":1,\"b\":2}\n\x1E{\"a\":3,\"b\":4}\n\x1E{\"a\":5,\"b\":6}\n"_padded;
        struct { padded_string_view json; stream_format fmt; } cases[] = {
            { nd, stream_format::newline_delimited },
            { seq, stream_format::json_sequence },
        };
        for (auto &c : cases) {
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS( parser.iterate_many(c.json, c.json.size(), c.fmt).get(stream) );
            size_t count = 0;
            int64_t total = 0;
            for (auto doc : stream) {
                int64_t a;
                ASSERT_SUCCESS( doc.find_field("a").get_int64().get(a) );
                total += a; count++;
            }
            ASSERT_EQUAL( count, 3 );
            ASSERT_EQUAL( total, 9 );
        }
        TEST_SUCCEED();
    }

    // A structural error abandons the current document: its iterator lets go
    // of the parser. Moving on used to restart that iterator in the middle of
    // the broken document, and the next walk read the parser through it. The
    // stream must stop at the broken document, reporting its error.
    bool stream_stops_after_fatal_error() {
        TEST_START();
        std::string lines = "{\"a\":1,\"b\" 1}\n";
        std::string seq = "\x1E{\"a\":1,\"b\" 1}\n";
        std::string commas = "{\"a\":1,\"b\" 1},";
        for (int i = 0; i < 20; i++) {
            lines += "{\"b\":2}\n";
            seq += "\x1E{\"b\":2}\n";
            commas += "{\"b\":2},";
        }
        struct { padded_string json; stream_format fmt; } cases[] = {
            { padded_string(lines), stream_format::whitespace_delimited },
            { padded_string(lines), stream_format::newline_delimited },
            { padded_string(seq), stream_format::json_sequence },
            { padded_string(commas), stream_format::comma_delimited },
        };
        for (auto &c : cases) {
            // One batch, then batches of a few documents (with threads, the
            // next batch is indexed while we iterate).
            for (size_t batch_size : { c.json.size(), size_t(64) }) {
                ondemand::parser parser;
                ondemand::document_stream stream;
                ASSERT_SUCCESS( parser.iterate_many(c.json, batch_size, c.fmt).get(stream) );
                size_t count = 0;
                for (auto doc : stream) {
                    ondemand::object obj;
                    auto error = doc.get_object().get(obj);
                    if (count == 0) {
                        ASSERT_SUCCESS( error );
                        error_code key_error = SUCCESS;
                        for (auto field : obj) {
                            std::string_view key;
                            key_error = field.unescaped_key().get(key);
                        }
                        ASSERT_ERROR( key_error, TAPE_ERROR );
                    } else {
                        ASSERT_ERROR( error, TAPE_ERROR );
                    }
                    count++;
                }
                ASSERT_EQUAL( count, 2 );
            }
        }
        TEST_SUCCEED();
    }

    bool delimited_full_read() {
        TEST_START();
        auto json = R"({"a":1,"b":2}
{"a":3,"b":4}
{"a":5,"b":6})"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(json, json.size(),
                                            stream_format::newline_delimited).get(stream) );
        size_t count = 0;
        int64_t total = 0;
        for (auto doc : stream) {
            ondemand::object obj;
            ASSERT_SUCCESS( doc.get_object().get(obj) );
            for (auto field : obj) {
                int64_t v;
                ASSERT_SUCCESS( field.value().get_int64().get(v) );
                total += v;
            }
            count++;
        }
        ASSERT_EQUAL( count, 3 );
        ASSERT_EQUAL( total, 21 );
        TEST_SUCCEED();
    }

    bool stdstring_with_format() {
        TEST_START();
        // A non-const std::string is padded in place, even without spare capacity.
        std::string json = "{\"a\":1}\n{\"a\":2}\n{\"a\":3}";
        json.shrink_to_fit();
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(json, ondemand::DEFAULT_BATCH_SIZE,
                                            stream_format::newline_delimited).get(stream) );
        size_t count = 0;
        int64_t total = 0;
        for (auto doc : stream) {
            int64_t v;
            ASSERT_SUCCESS( doc["a"].get_int64().get(v) );
            total += v;
            count++;
        }
        ASSERT_EQUAL( count, 3 );
        ASSERT_EQUAL( total, 6 );
        TEST_SUCCEED();
    }

    bool newline_delimited_edge_cases() {
        TEST_START();
        auto json = "{\"a\":1}\r\n{\"a\":2}\n\n{\"a\":3}\n"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(json, json.size(),
                                            stream_format::newline_delimited).get(stream) );
        size_t count = 0;
        int64_t total = 0;
        for (auto doc : stream) {
            int64_t a;
            ASSERT_SUCCESS( doc.find_field("a").get_int64().get(a) );
            total += a; count++;
        }
        ASSERT_EQUAL( count, 3 );
        ASSERT_EQUAL( total, 6 );
        TEST_SUCCEED();
    }

    bool newline_delimited_scalars() {
        TEST_START();
        auto json = "1\n2\n3\n4"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(json, json.size(),
                                            stream_format::newline_delimited).get(stream) );
        size_t count = 0;
        int64_t total = 0;
        for (auto doc : stream) {
            int64_t v;
            ASSERT_SUCCESS( doc.get_int64().get(v) );
            total += v; count++;
        }
        ASSERT_EQUAL( count, 4 );
        ASSERT_EQUAL( total, 10 );
        TEST_SUCCEED();
    }

    // raw_json() (and to_json_string) on a scalar document must not consume
    // the next document.
    bool raw_json_of_scalar_documents() {
        TEST_START();
        auto json = R"(1 "a" true [2] null {"b":3} 4)"_padded;
        const std::vector<std::string_view> expected = {"1", "\"a\"", "true", "[2]", "null", "{\"b\":3}", "4"};
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS( parser.iterate_many(json).get(stream) );
        std::vector<std::string> got;
        for (auto doc : stream) {
            std::string_view raw;
            ASSERT_SUCCESS( to_json_string(doc).get(raw) ); // calls raw_json()
            got.emplace_back(raw);
        }
        ASSERT_EQUAL( got.size(), expected.size() );
        for (size_t i = 0; i < got.size(); i++) { ASSERT_EQUAL( got[i], expected[i] ); }
        // Same after the scalar has already been read.
        auto numbers = "5 6 7"_padded;
        ASSERT_SUCCESS( parser.iterate_many(numbers).get(stream) );
        int64_t total = 0;
        size_t count = 0;
        for (auto doc : stream) {
            int64_t v;
            ASSERT_SUCCESS( doc.get_int64().get(v) );
            std::string_view raw;
            ASSERT_SUCCESS( to_json_string(doc).get(raw) );
            ASSERT_EQUAL( raw, std::to_string(v) );
            total += v; count++;
        }
        ASSERT_EQUAL( count, 3 );
        ASSERT_EQUAL( total, 18 );
        TEST_SUCCEED();
    }

    // raw_json() on each document of a stream ends on the last byte of the
    // document: it includes neither the white space or separator that follows
    // it nor, when a truncated document follows, that document.
    bool raw_json_ends_on_the_document() {
        TEST_START();
        struct test_case {
            stream_format format;
            std::string input;
            std::vector<std::string_view> expected;
            size_t truncated;
        };
        std::string long_escaped = "\"";
        long_escaped += std::string(40, 'a');
        long_escaped += "\\\""; // backslash then quote: an escaped quote
        long_escaped += std::string(40, 'b');
        long_escaped += "\\\\"; // two escaped backslashes
        long_escaped += std::string(40, 'c');
        long_escaped += "\"";
        std::string dense_escaped = "\"";
        for (int i = 0; i < 20; i++) { dense_escaped += "a\\\"b"; }
        dense_escaped += "\"";
        const std::vector<test_case> cases = {
            {stream_format::whitespace_delimited, "true [1] false {\"a\":1}  \"s\" \n",
             {"true", "[1]", "false", "{\"a\":1}", "\"s\""}, 0},
            {stream_format::whitespace_delimited, "1\n[2]\n{\"b\":3}\n\"x y\"\n",
             {"1", "[2]", "{\"b\":3}", "\"x y\""}, 0},
            {stream_format::whitespace_delimited, "1[2]\"s\"{\"k\":1}\"a\\\"b\" \"c\\\\\" -1.5e3",
             {"1", "[2]", "\"s\"", "{\"k\":1}", "\"a\\\"b\"", "\"c\\\\\"", "-1.5e3"}, 0},
            {stream_format::whitespace_delimited, "1 \"a b\" [2,", {"1", "\"a b\""}, 3},
            {stream_format::whitespace_delimited, "[1]  [2,", {"[1]"}, 3},
            {stream_format::whitespace_delimited, "1 " + long_escaped + " 2",
             {"1", long_escaped, "2"}, 0},
            {stream_format::whitespace_delimited, "1 " + dense_escaped + " 2",
             {"1", dense_escaped, "2"}, 0},
            {stream_format::comma_delimited, "1, [2] , {\"c\":3},\"q\" ,4",
             {"1", "[2]", "{\"c\":3}", "\"q\"", "4"}, 0},
            {stream_format::comma_delimited, "1, \"a\", [2,", {"1", "\"a\""}, 3},
            {stream_format::json_sequence, "\x1e" "1\n\x1e[2]\n\x1e\"s\"\n\x1e{\"d\":4}\n",
             {"1", "[2]", "\"s\"", "{\"d\":4}"}, 0},
        };
        for (const auto &c : cases) {
            padded_string json(c.input);
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS( parser.iterate_many(json, ondemand::DEFAULT_BATCH_SIZE, c.format).get(stream) );
            size_t i = 0;
            for (auto doc : stream) {
                std::string_view raw;
                ASSERT_SUCCESS( doc.raw_json().get(raw) );
                ASSERT_TRUE( i < c.expected.size() );
                ASSERT_EQUAL( raw, c.expected[i] );
                i++;
            }
            ASSERT_EQUAL( i, c.expected.size() );
            ASSERT_EQUAL( stream.truncated_bytes(), c.truncated );
        }
        TEST_SUCCEED();
    }

    // A finished document before a stray comma or colon stays in the stream.
    // The punctuation is reported on its own, not glued onto that document.
    bool document_before_stray_comma_or_colon() {
        TEST_START();
        struct test_case {
            stream_format format;
            std::string input;
            std::vector<std::string_view> expected;
            std::string_view error_source; // empty when the stream ends cleanly
        };
        const std::vector<test_case> cases = {
            {stream_format::whitespace_delimited, R"({"ok":1} {"ok":2},)",
             {R"({"ok":1})", R"({"ok":2})"}, ","},
            {stream_format::whitespace_delimited, R"({"ok":1} {"ok":2}:)",
             {R"({"ok":1})", R"({"ok":2})"}, ":"},
            {stream_format::whitespace_delimited, R"({"a":1},{"b":2},)",
             {R"({"a":1})"}, R"(,{"b":2},)"},
            {stream_format::whitespace_delimited, R"({"a":1},{"b":2}:)",
             {R"({"a":1})"}, R"(,{"b":2}:)"},
            {stream_format::comma_delimited, R"({"a":1},{"b":2}:)",
             {R"({"a":1})", R"({"b":2})"}, ":"},
            {stream_format::comma_delimited, R"({"a":1},{"b":2},)",
             {R"({"a":1})", R"({"b":2})"}, ""},
            {stream_format::comma_delimited, R"({"a":1},{"b":2})",
             {R"({"a":1})", R"({"b":2})"}, ""},
            {stream_format::whitespace_delimited, R"({"ok":1} {"ok":2})",
             {R"({"ok":1})", R"({"ok":2})"}, ""},
        };
        for (const auto &c : cases) {
            padded_string json(c.input);
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS( parser.iterate_many(json, ondemand::DEFAULT_BATCH_SIZE, c.format).get(stream) );
            auto i = stream.begin();
            for (std::string_view want : c.expected) {
                ASSERT_TRUE( i != stream.end() );
                ondemand::document_reference doc;
                ASSERT_SUCCESS( (*i).get(doc) );
                std::string_view raw;
                ASSERT_SUCCESS( doc.raw_json().get(raw) );
                ASSERT_EQUAL( raw, want );
                ++i;
            }
            if (!c.error_source.empty()) {
                ASSERT_TRUE( i != stream.end() );
                ASSERT_ERROR( i.error(), TAPE_ERROR );
                ASSERT_EQUAL( i.source(), c.error_source );
                ++i;
            }
            ASSERT_TRUE( i == stream.end() );
        }
        TEST_SUCCEED();
    }

    // A stray colon before another value is not a document, including when a
    // batch boundary falls on it and the next batch ends in an ordinary object.
    bool stray_colon_is_not_a_document() {
        TEST_START();
        struct test_case {
            stream_format format;
            std::string input;
            size_t batch_size;
            std::vector<std::string_view> expected;
        };
        std::string sequence;
        for (int n = 0; n < 3; n++) { sequence += "\x1e{\"a\":1}\n"; }
        sequence += ':';
        sequence += "\x1e{\"b\":2}\n";
        const std::vector<test_case> cases = {
            {stream_format::comma_delimited,
             R"({"a":1},{"a":1},{"a":1},{"a":1}:{"b":2})", 32,
             {R"({"a":1})", R"({"a":1})", R"({"a":1})", R"({"a":1})"}},
            {stream_format::comma_delimited,
             R"({"a":1},{"a":1},{"a":1},:{"b":2},{"c":4})", 32,
             {R"({"a":1})", R"({"a":1})", R"({"a":1})"}},
            {stream_format::comma_delimited, R"({"a":1}:{"b":2})", 1000000,
             {R"({"a":1})"}},
            {stream_format::comma_delimited, R"({"a":1},{"b":2}:{"c":3})", 1000000,
             {R"({"a":1})", R"({"b":2})"}},
            {stream_format::json_sequence, sequence, 32,
             {R"({"a":1})", R"({"a":1})", R"({"a":1})"}},
        };
        const bool threaded_modes[] = {
            false
#ifdef SIMDJSON_THREADS_ENABLED
            , true
#endif
        };
        for (bool threaded : threaded_modes) {
            for (const auto &c : cases) {
                padded_string json(c.input);
                ondemand::parser parser;
                parser.threaded = threaded;
                ondemand::document_stream stream;
                ASSERT_SUCCESS(parser.iterate_many(json, c.batch_size, c.format).get(stream));
                auto i = stream.begin();
                for (std::string_view want : c.expected) {
                    ASSERT_TRUE(i != stream.end());
                    ondemand::document_reference doc;
                    ASSERT_SUCCESS((*i).get(doc));
                    std::string_view raw;
                    ASSERT_SUCCESS(doc.raw_json().get(raw));
                    ASSERT_EQUAL(raw, want);
                    ++i;
                }
                ASSERT_TRUE(i != stream.end());
                ASSERT_ERROR(i.error(), TAPE_ERROR);
                ASSERT_TRUE(!i.source().empty() && i.source().front() == ':');
                ++i;
                ASSERT_TRUE(i == stream.end());
            }
        }
        TEST_SUCCEED();
    }

    // A parser allocated past the default 1024 levels must still return a
    // finished document nested more deeply than that, then the document after it.
    bool deep_array_element_respects_parser_depth() {
        TEST_START();
        for (size_t levels : {size_t(1025), size_t(5000)}) {
            std::string element = "0";
            for (size_t i = 0; i < levels; i++) {
                element.insert(element.begin(), '[');
                element.push_back(']');
            }
            std::string input = "[" + element + ",{}]";
            padded_string json(input);
            ondemand::parser parser;
            ASSERT_SUCCESS(parser.allocate(json.size() + 1024, levels + 8));
            ondemand::document_stream stream;
            ASSERT_SUCCESS(parser.iterate_many(json, json.size(), stream_format::comma_delimited_array).get(stream));
            auto i = stream.begin();
            ASSERT_TRUE(i != stream.end());
            ondemand::document_reference doc;
            ASSERT_SUCCESS((*i).get(doc));
            ++i;
            ASSERT_TRUE(i != stream.end());
            ASSERT_SUCCESS((*i).get(doc));
            std::string_view raw;
            ASSERT_SUCCESS(doc.raw_json().get(raw));
            ASSERT_EQUAL(raw, "{}");
            ++i;
            ASSERT_TRUE(i == stream.end());
        }
        TEST_SUCCEED();
    }

    // max_depth is a development check. A smaller value must not drop a valid
    // deeper document from a release stream, and a large value must still
    // parse a shallow array.
    bool small_max_depth_keeps_nested_document() {
        TEST_START();
        padded_string json(std::string("[{},[[[0]]]]"));
        ondemand::parser parser;
        ASSERT_SUCCESS(parser.allocate(4096, 2));
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json, json.size(), stream_format::comma_delimited_array).get(stream));
        auto i = stream.begin();
        ASSERT_TRUE(i != stream.end());
        ondemand::document_reference doc;
        ASSERT_SUCCESS((*i).get(doc));
        std::string_view raw;
        ASSERT_SUCCESS(doc.raw_json().get(raw));
        ASSERT_EQUAL(raw, "{}");
        ++i;
        ASSERT_TRUE(i != stream.end());
        ASSERT_SUCCESS((*i).get(doc));
        ASSERT_SUCCESS(doc.raw_json().get(raw));
        ASSERT_EQUAL(raw, "[[[0]]]");
        ++i;
        ASSERT_TRUE(i == stream.end());
        ASSERT_EQUAL(stream.truncated_bytes(), 0);
        TEST_SUCCEED();
    }

    // raw_json_token() of a value at the end of the last document of a stream
    // is empty. The value after the ':' of an incomplete last document sits at
    // the end of the structural indexes, and the index after it holds the start
    // of the truncated bytes, which can come before the end of the input: the
    // token length wrapped around to ~4 GB, and to_json_string(value&), which
    // trims the token, read past the input.
    bool raw_json_token_in_truncated_last_document() {
        TEST_START();
        const std::vector<std::pair<stream_format, std::string>> cases = {
            {stream_format::whitespace_delimited, "},{\"\":\""},
            {stream_format::newline_delimited, "},{\"\":\""},
            {stream_format::comma_delimited, "},{\"\":\""},
            {stream_format::json_sequence, "},{\"\":\""},
            {stream_format::whitespace_delimited, "{\"a\":1}},{\"b\":\""},
            {stream_format::json_sequence, "\x1e}\x1e{\"\":\""},
        };
        for (const auto &c : cases) {
            padded_string json(c.second);
            const char *end = json.data() + json.size();
            ondemand::parser parser;
            ondemand::document_stream stream;
            ASSERT_SUCCESS( parser.iterate_many(json, ondemand::DEFAULT_BATCH_SIZE, c.first).get(stream) );
            for (auto i = stream.begin(); i != stream.end(); ++i) {
                ondemand::document_reference ref;
                if ((*i).get(ref)) { break; }
                ondemand::document &doc = ref;
                ondemand::object obj;
                if (!doc.get_object().get(obj)) {
                    for (auto field : obj) {
                        ondemand::value v;
                        if (field.value().get(v)) { break; }
                        std::string_view token = v.raw_json_token();
                        ASSERT_TRUE( token.data() <= end );
                        ASSERT_TRUE( token.size() <= size_t(end - token.data()) );
                        std::string_view json_string;
                        if (!to_json_string(v).get(json_string)) {
                            ASSERT_TRUE( json_string.size() <= size_t(end - json_string.data()) );
                        }
                        break;
                    }
                }
                if (!doc.is_alive()) { break; }
                // Read each document to its end, as an application logging it
                // would: the stream then goes on to the incomplete last document.
                doc.rewind();
                std::string_view whole;
                auto whole_error = to_json_string(doc).get(whole);
                (void)whole_error;
                if (!doc.is_alive()) { break; }
            }
        }
        TEST_SUCCEED();
    }

    // Same documents as whitespace_delimited, including across batch
    // boundaries where the fast path runs out of delimiters and falls back.
    bool newline_delimited_agrees_with_default() {
        TEST_START();
        auto json = R"({"x":[1,2,3],"y":{"z":"s"}}
{"x":[],"y":{"z":"t"}}
{"x":[4],"y":{"z":"u"}})"_padded;
        const stream_format formats[2] = {stream_format::whitespace_delimited,
                                          stream_format::newline_delimited};
        for (size_t batch : {size_t(64), size_t(128), json.size()}) {
            std::vector<std::string> got[2];
            for (int which = 0; which < 2; which++) {
                ondemand::parser parser;
                ondemand::document_stream stream;
                ASSERT_SUCCESS( parser.iterate_many(json, batch, formats[which]).get(stream) );
                for (auto doc : stream) {
                    std::string_view z;
                    ASSERT_SUCCESS( doc["y"]["z"].get_string().get(z) );
                    got[which].emplace_back(z);
                }
            }
            ASSERT_EQUAL( got[0].size(), got[1].size() );
            for (size_t i = 0; i < got[0].size(); i++) { ASSERT_EQUAL( got[0][i], got[1][i] ); }
        }
        TEST_SUCCEED();
    }

    bool stress_data_race() {
        TEST_START();
        // Correct JSON.
        auto input = R"([1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] )"_padded;;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(input, 32).get(stream));
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            ASSERT_SUCCESS(i.error());
        }
        TEST_SUCCEED();
    }

    bool stress_data_race_with_error() {
        TEST_START();
        #if SIMDJSON_THREAD_ENABLED
        std::cout << "ENABLED" << std::endl;
        #endif
        // Intentionally broken
        auto input = R"([1,23] [1,23] [1,23] [1,23 [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] [1,23] )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(input, 32).get(stream));
        size_t count{0};
        for(auto i = stream.begin(); i != stream.end(); ++i) {
            auto error = i.error();
            if(count <= 3) {
                ASSERT_SUCCESS(error);
            } else {
                ASSERT_ERROR(error,INCOMPLETE_ARRAY_OR_OBJECT);
                break;
            }
            count++;
        }
        TEST_SUCCEED();
    }

    bool fuzzaccess() {
        TEST_START();
        // Issue 38801 in oss-fuzz
        auto json = "\xff         \n~~\n{}"_padded;
        ondemand::parser parser;
        ondemand::document_stream docs;
        ASSERT_SUCCESS(parser.iterate_many(json).get(docs));
        size_t bool_count = 0;
        size_t total_count = 0;
        for (auto doc : docs) {
          total_count++;
          bool b;
          if(doc.get_bool().get(b) == SUCCESS) { bool_count +=b; }
          // If we don't access the document at all, other than get_bool(),
          // then some simdjson kernels will allow you to iterate through
          // 3 'documents'. By trying to access the content, we make the iteration
          // terminate after the first 'document'.
          std::string_view document_string;
          if(doc.get_string().get(document_string) != SUCCESS) { break; }
        }
        return (bool_count == 0) && (total_count == 1);
    }

    bool string_with_trailing() {
        TEST_START();
        auto json = R"( "a string" badstuff )"_padded;
        ondemand::parser parser;
        ondemand::document_stream doc;
        ASSERT_SUCCESS(parser.iterate_many(json).get(doc));
        std::string_view view;
        ASSERT_SUCCESS((*doc.begin()).get_string().get(view));
        ASSERT_EQUAL(view,"a string");
        TEST_SUCCEED();
    }

    bool uint64_with_trailing() {
        TEST_START();
        auto json = R"( 133 badstuff )"_padded;
        ondemand::parser parser;
        ondemand::document_stream doc;
        ASSERT_SUCCESS(parser.iterate_many(json).get(doc));
        uint64_t x;
        ASSERT_SUCCESS((*doc.begin()).get_uint64().get(x));
        ASSERT_EQUAL(x,133);
        TEST_SUCCEED();
    }

    bool int64_with_trailing() {
        TEST_START();
        auto json = R"( 133 badstuff )"_padded;
        ondemand::parser parser;
        ondemand::document_stream doc;
        ASSERT_SUCCESS(parser.iterate_many(json).get(doc));
        int64_t x;
        ASSERT_SUCCESS((*doc.begin()).get_int64().get(x));
        ASSERT_EQUAL(x,133);
        TEST_SUCCEED();
    }

    bool uint32_with_trailing() {
        TEST_START();
        auto json = R"( 133 badstuff )"_padded;
        ondemand::parser parser;
        ondemand::document_stream doc;
        ASSERT_SUCCESS(parser.iterate_many(json).get(doc));
        uint32_t x;
        ASSERT_SUCCESS((*doc.begin()).get_uint32().get(x));
        ASSERT_EQUAL(x,133);
        TEST_SUCCEED();
    }

    bool int32_with_trailing() {
        TEST_START();
        auto json = R"( 133 badstuff )"_padded;
        ondemand::parser parser;
        ondemand::document_stream doc;
        ASSERT_SUCCESS(parser.iterate_many(json).get(doc));
        int32_t x;
        ASSERT_SUCCESS((*doc.begin()).get_int32().get(x));
        ASSERT_EQUAL(x,133);
        TEST_SUCCEED();
    }

    bool double_with_trailing() {
        TEST_START();
        auto json = R"( 133 badstuff )"_padded;
        ondemand::parser parser;
        ondemand::document_stream doc;
        ASSERT_SUCCESS(parser.iterate_many(json).get(doc));
        double x;
        ASSERT_SUCCESS((*doc.begin()).get_double().get(x));
        ASSERT_EQUAL(x,133);
        TEST_SUCCEED();
    }


    bool bool_with_trailing() {
        TEST_START();
        auto json = R"( true badstuff )"_padded;
        ondemand::parser parser;
        ondemand::document_stream doc;
        ASSERT_SUCCESS(parser.iterate_many(json).get(doc));
        bool x;
        ASSERT_SUCCESS((*doc.begin()).get_bool().get(x));
        ASSERT_EQUAL(x,true);
        TEST_SUCCEED();
    }

    bool null_with_trailing() {
        TEST_START();
        auto json = R"( null badstuff )"_padded;
        ondemand::parser parser;
        ondemand::document_stream doc;
        ASSERT_SUCCESS(parser.iterate_many(json).get(doc));
        bool n;
        ASSERT_SUCCESS((*doc.begin()).is_null().get(n));
        ASSERT_EQUAL(n,true);
        TEST_SUCCEED();
    }

    bool json_sequence_tests() {
        TEST_START();
        ondemand::parser parser;
        ondemand::document_stream stream;

        // Verify enum values
        static_assert(static_cast<int>(simdjson::stream_format::whitespace_delimited) == 0, "whitespace_delimited should be 0");
        static_assert(static_cast<int>(simdjson::stream_format::json_sequence) == 1, "json_sequence should be 1");

        SUBTEST("whitespace_delimited format works", ([&]() {
            auto input = R"({"a":1} {"b":2} {"c":3})"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::whitespace_delimited).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(3));
            return true;
        }()));

        SUBTEST("basic RS-delimited objects with LF", ([&]() {
            auto input = "\x1e{\"a\":1}\n\x1e{\"b\":2}\n\x1e{\"c\":3}\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            const char* keys[] = {"a", "b", "c"};
            int64_t expected[] = {1, 2, 3};
            size_t count = 0;
            for (auto doc : stream) {
                ASSERT_SUCCESS(doc.error());
                int64_t value;
                ASSERT_SUCCESS(doc[keys[count]].get(value));
                ASSERT_EQUAL(value, expected[count]);
                count++;
            }
            ASSERT_EQUAL(count, size_t(3));
            return true;
        }()));

        SUBTEST("multiple documents without trailing LF", ([&]() {
            auto input = "\x1e{\"a\":1}\x1e{\"b\":2}\x1e{\"c\":3}"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(3));
            return true;
        }()));

        SUBTEST("single document without LF", ([&]() {
            auto input = "\x1e{\"a\":1}"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(1));
            return true;
        }()));

        SUBTEST("scalar documents", ([&]() {
            auto input = "\x1e" "42\n" "\x1e" "\"hello\"\n" "\x1e" "true\n" "\x1e" "null\n" "\x1e" "[1,2,3]\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(5));
            return true;
        }()));

        SUBTEST("current_index points to JSON value not RS", ([&]() {
            // Layout: RS(0) 1(1) LF(2) RS(3) 2(4) LF(5)
            auto input = "\x1e" "1\n" "\x1e" "2\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();
            ASSERT_EQUAL(it.current_index(), size_t(1));  // "1" at position 1
            ++it;
            ASSERT_EQUAL(it.current_index(), size_t(4));  // "2" at position 4
            return true;
        }()));

        SUBTEST("RS-only input produces 0 documents", ([&]() {
            auto input = "\x1e\n\x1e\n"_padded;
            auto result = parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream);
            // We accept either EMPTY error or successful iteration with 0 documents
            if (result == simdjson::SUCCESS) {
                size_t count = 0;
                for (auto doc : stream) { (void)doc; count++; }
                ASSERT_EQUAL(count, size_t(0));
            }
            // EMPTY error is also acceptable
            return true;
        }()));

        SUBTEST("RS-only input variants accept EMPTY or zero documents", ([&]() {
            // Several RS-only patterns. For each, iterate_many must either:
            //   (a) succeed and yield zero documents on iteration, or
            //   (b) report simdjson::EMPTY.
            // Any other outcome (including a non-EMPTY error, or producing
            // ghost documents) is a failure.
            const std::string inputs[] = {
                "\x1e"s,                  // single RS, no LF
                "\x1e\n"s,                // RS + LF
                "\x1e\x1e"s,              // back-to-back RS
                "\x1e \t\n"s,             // RS + whitespace
                "\x1e\n\x1e\n\x1e\n"s,    // three RSes, no payloads
            };
            for (const auto& s : inputs) {
                auto input = simdjson::padded_string(s);
                auto result = parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream);
                if (result == simdjson::SUCCESS) {
                    size_t count = 0;
                    for (auto doc : stream) { (void)doc; count++; }
                    ASSERT_EQUAL(count, size_t(0));
                } else {
                    ASSERT_EQUAL(result, simdjson::EMPTY);
                }
            }
            return true;
        }()));

        SUBTEST("string documents current_index and source", ([&]() {
            // Layout: RS(0) "(1) h(2) e(3) l(4) l(5) o(6) "(7) LF(8)
            //         RS(9) "(10) w(11) o(12) r(13) l(14) d(15) "(16) LF(17)
            // Regression test: when RS is followed by a JSON string, the
            // first structural after the RS is the opening quote. The stream
            // must report the document position at the opening quote (not the
            // RS) and source() must yield the quoted string verbatim.
            auto input = "\x1e\"hello\"\n\x1e\"world\"\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();
            ASSERT_EQUAL(it.current_index(), size_t(1));
            ASSERT_EQUAL(it.source(), std::string_view("\"hello\""));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                std::string_view sv;
                ASSERT_SUCCESS(doc.get_string().get(sv));
                ASSERT_EQUAL(sv, std::string_view("hello"));
            }
            ++it;
            ASSERT_EQUAL(it.current_index(), size_t(10));
            ASSERT_EQUAL(it.source(), std::string_view("\"world\""));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                std::string_view sv;
                ASSERT_SUCCESS(doc.get_string().get(sv));
                ASSERT_EQUAL(sv, std::string_view("world"));
            }
            return true;
        }()));

        SUBTEST("whitespace between RS and value", ([&]() {
            auto input = "\x1e  {\"a\":1}\n\x1e\t\n{\"b\":2}\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(2));
            return true;
        }()));

        SUBTEST("mixed document types in sequence", ([&]() {
            auto input = "\x1e" "123\n" "\x1e" "{\"x\":1}\n" "\x1e" "[1,2]\n" "\x1e" "\"str\"\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();
            // Doc 0: number
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                int64_t num; ASSERT_SUCCESS(doc.get_int64().get(num)); ASSERT_EQUAL(num, int64_t(123));
            }
            ++it;
            // Doc 1: object
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                int64_t x; ASSERT_SUCCESS(doc["x"].get(x)); ASSERT_EQUAL(x, int64_t(1));
            }
            ++it;
            // Doc 2: array
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                ondemand::array arr; ASSERT_SUCCESS(doc.get_array().get(arr));
            }
            ++it;
            // Doc 3: string
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                std::string_view sv; ASSERT_SUCCESS(doc.get_string().get(sv)); ASSERT_EQUAL(sv, std::string_view("str"));
            }
            return true;
        }()));

        SUBTEST("source returns correct document slice", ([&]() {
            auto input = "\x1e" "[1,2,3]\n" "\x1e" "{\"a\":1}\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();
            ASSERT_EQUAL(it.source(), std::string_view("[1,2,3]"));
            ++it;
            ASSERT_EQUAL(it.source(), std::string_view("{\"a\":1}"));
            return true;
        }()));

        SUBTEST("multibatch current_index and source", ([&]() {
            auto input = "\x1e {\"a\":1}\n\x1e\t{\"b\":2}\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, 10, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();
            ASSERT_EQUAL(it.current_index(), size_t(2));
            ASSERT_EQUAL(it.source(), std::string_view("{\"a\":1}"));
            ++it;
            ASSERT_EQUAL(it.current_index(), size_t(12));
            ASSERT_EQUAL(it.source(), std::string_view("{\"b\":2}"));
            return true;
        }()));

        SUBTEST("small batch reports capacity", ([&]() {
            std::string json_sequence_input = "\x1e[";
            for (size_t i = 0; i < 2000; i++) {
                json_sequence_input += '1';
                json_sequence_input += (i + 1 < 2000 ? ',' : ']');
            }
            json_sequence_input += '\n';
            auto input = simdjson::padded_string(json_sequence_input);
            ASSERT_SUCCESS(parser.iterate_many(input, 1024, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();
            ASSERT_ERROR(it.error(), CAPACITY);
            return true;
        }()));

        SUBTEST("scalar trio: number, true, string", ([&]() {
            // Layout: RS(0) 1(1) LF(2) RS(3) t(4) r(5) u(6) e(7) LF(8)
            //         RS(9) "(10) x(11) "(12) LF(13)
            auto input = "\x1e" "1\n" "\x1e" "true\n" "\x1e" "\"x\"\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();

            // doc 0: number 1
            ASSERT_EQUAL(it.current_index(), size_t(1));
            ASSERT_EQUAL(it.source(), std::string_view("1"));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, int64_t(1));
            }
            ++it;

            // doc 1: true
            ASSERT_EQUAL(it.current_index(), size_t(4));
            ASSERT_EQUAL(it.source(), std::string_view("true"));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                bool v; ASSERT_SUCCESS(doc.get_bool().get(v));
                ASSERT_TRUE(v);
            }
            ++it;

            // doc 2: "x"
            ASSERT_EQUAL(it.current_index(), size_t(10));
            ASSERT_EQUAL(it.source(), std::string_view("\"x\""));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                std::string_view sv; ASSERT_SUCCESS(doc.get_string().get(sv));
                ASSERT_EQUAL(sv, std::string_view("x"));
            }
            return true;
        }()));

        SUBTEST("scalar trio multibatch (small batch_size)", ([&]() {
            // Same input as the scalar trio test, but batch_size=6 forces
            // the stream through multiple stage1 invocations. Behavior must
            // match the single-batch case for current_index and source.
            auto input = "\x1e" "1\n" "\x1e" "true\n" "\x1e" "\"x\"\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, 6, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();

            ASSERT_EQUAL(it.current_index(), size_t(1));
            ASSERT_EQUAL(it.source(), std::string_view("1"));
            ++it;
            ASSERT_EQUAL(it.current_index(), size_t(4));
            ASSERT_EQUAL(it.source(), std::string_view("true"));
            ++it;
            ASSERT_EQUAL(it.current_index(), size_t(10));
            ASSERT_EQUAL(it.source(), std::string_view("\"x\""));
            return true;
        }()));

        SUBTEST("large synthetic scalar stream multibatch", ([&]() {
            // Stress the windowing / multi-stage1 path with 256 RS-prefixed
            // scalar documents rotating through all four scalar types. A
            // small batch_size (64) forces ~25 stage1 invocations over
            // ~1.5 KB of input. Every document must parse and appear in
            // order.
            constexpr size_t N = 256;
            std::string bytes;
            for (size_t i = 0; i < N; i++) {
                bytes += '\x1e';
                switch (i % 4) {
                    case 0: bytes += std::to_string(i); break;
                    case 1: bytes += (i & 1) ? "true" : "false"; break;
                    case 2: bytes += "\"s" + std::to_string(i) + "\""; break;
                    case 3: bytes += "null"; break;
                }
                bytes += '\n';
            }
            auto input = simdjson::padded_string(bytes);
            ASSERT_SUCCESS(parser.iterate_many(input, 64, simdjson::stream_format::json_sequence).get(stream));
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < N);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                switch (i % 4) {
                    case 0: {
                        int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                        ASSERT_EQUAL(v, int64_t(i));
                        break;
                    }
                    case 1: {
                        bool v; ASSERT_SUCCESS(doc.get_bool().get(v));
                        ASSERT_EQUAL(v, bool(i & 1));
                        break;
                    }
                    case 2: {
                        std::string_view v; ASSERT_SUCCESS(doc.get_string().get(v));
                        std::string want = "s" + std::to_string(i);
                        ASSERT_EQUAL(v, std::string_view(want));
                        break;
                    }
                    case 3: {
                        bool is_null;
                        ASSERT_SUCCESS(doc.is_null().get(is_null));
                        ASSERT_TRUE(is_null);
                        break;
                    }
                }
                i++;
            }
            ASSERT_EQUAL(i, N);
            return true;
        }()));

        SUBTEST("large synthetic scalar stream multibatch with separator noise", ([&]() {
            // Same as the large stress test, but with extra RSes sprinkled
            // every 7 documents (empty leading record within a valid
            // record sequence) plus a trailing bare RS. Strict
            // assertions: every document must come through and parse
            // cleanly, with the correct typed value.
            constexpr size_t N = 256;
            std::string bytes;
            for (size_t i = 0; i < N; i++) {
                bytes += '\x1e';
                if (i % 7 == 0 && i > 0) { bytes += '\x1e'; }  // empty record
                switch (i % 4) {
                    case 0: bytes += std::to_string(i); break;
                    case 1: bytes += (i & 1) ? "true" : "false"; break;
                    case 2: bytes += "\"s" + std::to_string(i) + "\""; break;
                    case 3: bytes += "null"; break;
                }
                bytes += '\n';
            }
            bytes += '\x1e';  // trailing bare RS
            auto input = simdjson::padded_string(bytes);
            ASSERT_SUCCESS(parser.iterate_many(input, 64, simdjson::stream_format::json_sequence).get(stream));
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < N);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                switch (i % 4) {
                    case 0: {
                        int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                        ASSERT_EQUAL(v, int64_t(i));
                        break;
                    }
                    case 1: {
                        bool v; ASSERT_SUCCESS(doc.get_bool().get(v));
                        ASSERT_EQUAL(v, bool(i & 1));
                        break;
                    }
                    case 2: {
                        std::string_view v; ASSERT_SUCCESS(doc.get_string().get(v));
                        std::string want = "s" + std::to_string(i);
                        ASSERT_EQUAL(v, std::string_view(want));
                        break;
                    }
                    case 3: {
                        bool is_null;
                        ASSERT_SUCCESS(doc.is_null().get(is_null));
                        ASSERT_TRUE(is_null);
                        break;
                    }
                }
                i++;
            }
            ASSERT_EQUAL(i, N);
            return true;
        }()));

        // -------- RS spacing variants --------
        // The scanner classifies 0x1E as a scalar character, so the way an
        // RS is positioned relative to surrounding whitespace affects what
        // structural_indexes look like after stage1. These tests lock down
        // every reasonable arrangement: RS followed by the canonical LF,
        // by CRLF, by space, by tab, by mixed whitespace, with whitespace
        // on both sides, and tight (no surrounding whitespace at all)
        // around containers and strings.

        SUBTEST("RS followed by LF then value (canonical RFC)", ([&]() {
            // bytes: 1e 31 0a 1e 32 0a 1e 33 0a
            auto input = "\x1e" "1\n" "\x1e" "2\n" "\x1e" "3\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            int64_t expected[3] = {1, 2, 3};
            size_t expected_idx[3] = {1, 4, 7};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 3);
                ASSERT_EQUAL(it.current_index(), expected_idx[i]);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, expected[i]);
                i++;
            }
            ASSERT_EQUAL(i, size_t(3));
            return true;
        }()));

        SUBTEST("RS followed by CRLF then value", ([&]() {
            // bytes: 1e 31 0d 0a 1e 32 0d 0a 1e 33 0d 0a
            auto input = "\x1e" "1\r\n" "\x1e" "2\r\n" "\x1e" "3\r\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            int64_t expected[3] = {1, 2, 3};
            size_t expected_idx[3] = {1, 5, 9};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 3);
                ASSERT_EQUAL(it.current_index(), expected_idx[i]);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, expected[i]);
                i++;
            }
            ASSERT_EQUAL(i, size_t(3));
            return true;
        }()));

        SUBTEST("RS followed by single space then value", ([&]() {
            // bytes: 1e 20 31 0a 1e 20 32 0a 1e 20 33 0a
            auto input = "\x1e 1\n\x1e 2\n\x1e 3\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            int64_t expected[3] = {1, 2, 3};
            size_t expected_idx[3] = {2, 6, 10};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 3);
                ASSERT_EQUAL(it.current_index(), expected_idx[i]);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, expected[i]);
                i++;
            }
            ASSERT_EQUAL(i, size_t(3));
            return true;
        }()));

        SUBTEST("RS followed by tab then value", ([&]() {
            // bytes: 1e 09 31 0a 1e 09 32 0a 1e 09 33 0a
            auto input = "\x1e\t1\n\x1e\t2\n\x1e\t3\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            int64_t expected[3] = {1, 2, 3};
            size_t expected_idx[3] = {2, 6, 10};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 3);
                ASSERT_EQUAL(it.current_index(), expected_idx[i]);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, expected[i]);
                i++;
            }
            ASSERT_EQUAL(i, size_t(3));
            return true;
        }()));

        SUBTEST("RS followed by mixed whitespace then value", ([&]() {
            // All four JSON whitespace characters between the RS and the
            // value. bytes: 1e 20 09 0d 0a 31 0a 1e 20 09 0d 0a 32 0a
            auto input = "\x1e \t\r\n1\n\x1e \t\r\n2\n"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            int64_t expected[2] = {1, 2};
            size_t expected_idx[2] = {5, 12};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 2);
                ASSERT_EQUAL(it.current_index(), expected_idx[i]);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, expected[i]);
                i++;
            }
            ASSERT_EQUAL(i, size_t(2));
            return true;
        }()));

        SUBTEST("RS with whitespace on both sides of scalar value", ([&]() {
            // Whitespace after the RS AND between the value and the next RS.
            // bytes: 1e 20 31 20 1e 20 32 20 1e 20 33
            auto input = "\x1e 1 \x1e 2 \x1e 3"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            int64_t expected[3] = {1, 2, 3};
            size_t expected_idx[3] = {2, 6, 10};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 3);
                ASSERT_EQUAL(it.current_index(), expected_idx[i]);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, expected[i]);
                i++;
            }
            ASSERT_EQUAL(i, size_t(3));
            return true;
        }()));

        SUBTEST("tight RS around arrays (no whitespace anywhere)", ([&]() {
            // No whitespace between RS and value, between values, or
            // anywhere else. Arrays survive because their closing ']' is a
            // structural character that naturally terminates the preceding
            // scalar run.
            // bytes: 1e 5b 31 2c 32 5d 1e 5b 33 2c 34 5d 1e 5b 35 2c 36 5d
            auto input = "\x1e[1,2]\x1e[3,4]\x1e[5,6]"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            size_t expected_idx[3] = {1, 7, 13};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 3);
                ASSERT_EQUAL(it.current_index(), expected_idx[i]);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                ondemand::array arr;
                ASSERT_SUCCESS(doc.get_array().get(arr));
                size_t n = 0;
                for (auto e : arr) { (void)e; n++; }
                ASSERT_EQUAL(n, size_t(2));
                i++;
            }
            ASSERT_EQUAL(i, size_t(3));
            return true;
        }()));

        SUBTEST("tight RS around string scalars (no whitespace anywhere)", ([&]() {
            // bytes: 1e 22 61 22 1e 22 62 22 1e 22 63 22
            auto input = "\x1e\"a\"\x1e\"b\"\x1e\"c\""_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            const char* expected[3] = {"a", "b", "c"};
            size_t expected_idx[3] = {1, 5, 9};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 3);
                ASSERT_EQUAL(it.current_index(), expected_idx[i]);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                std::string_view sv;
                ASSERT_SUCCESS(doc.get_string().get(sv));
                ASSERT_EQUAL(sv, std::string_view(expected[i]));
                i++;
            }
            ASSERT_EQUAL(i, size_t(3));
            return true;
        }()));

        SUBTEST("tight RS around mixed containers (no whitespace anywhere)", ([&]() {
            // Object, array, object - all back-to-back with only RS between.
            auto input = "\x1e{\"a\":1}\x1e[1,2]\x1e{\"b\":2}"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            auto it = stream.begin();

            // doc 0: {"a":1}
            ASSERT_EQUAL(it.current_index(), size_t(1));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                int64_t a; ASSERT_SUCCESS(doc["a"].get(a));
                ASSERT_EQUAL(a, int64_t(1));
            }
            ++it;

            // doc 1: [1,2]
            ASSERT_EQUAL(it.current_index(), size_t(9));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                ondemand::array arr;
                ASSERT_SUCCESS(doc.get_array().get(arr));
                size_t arr_count = 0;
                for (auto e : arr) { (void)e; arr_count++; }
                ASSERT_EQUAL(arr_count, size_t(2));
            }
            ++it;

            // doc 2: {"b":2}
            ASSERT_EQUAL(it.current_index(), size_t(15));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                int64_t b; ASSERT_SUCCESS(doc["b"].get(b));
                ASSERT_EQUAL(b, int64_t(2));
            }
            return true;
        }()));

        SUBTEST("tight RS multibatch: 100 objects no whitespace, bs=32", ([&]() {
            // 100 tight objects `\x1e{"i":0}\x1e{"i":1}...` with a small
            // batch size to stress the multibatch path. Objects are
            // delimited by their closing '}' so this case works without
            // any whitespace.
            constexpr size_t N = 100;
            std::string bytes;
            for (size_t i = 0; i < N; i++) {
                bytes += '\x1e';
                bytes += "{\"i\":";
                bytes += std::to_string(i);
                bytes += "}";
            }
            auto input = simdjson::padded_string(bytes);
            ASSERT_SUCCESS(parser.iterate_many(input, 32, simdjson::stream_format::json_sequence).get(stream));
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < N);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v;
                ASSERT_SUCCESS(doc["i"].get(v));
                ASSERT_EQUAL(v, int64_t(i));
                i++;
            }
            ASSERT_EQUAL(i, N);
            return true;
        }()));

        SUBTEST("spaced RS multibatch: 100 int scalars RS+space+value+LF, bs=32", ([&]() {
            // 100 int scalars shaped as `\x1e <n>\n` each. Small batch
            // size (32) forces ~16 stage1 invocations over the ~500 byte
            // input.
            constexpr size_t N = 100;
            std::string bytes;
            for (size_t i = 0; i < N; i++) {
                bytes += '\x1e';
                bytes += ' ';
                bytes += std::to_string(i);
                bytes += '\n';
            }
            auto input = simdjson::padded_string(bytes);
            ASSERT_SUCCESS(parser.iterate_many(input, 32, simdjson::stream_format::json_sequence).get(stream));
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < N);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v;
                ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, int64_t(i));
                i++;
            }
            ASSERT_EQUAL(i, N);
            return true;
        }()));

        SUBTEST("leading/trailing/repeated RS separators around scalars", ([&]() {
            // RFC 7464 says each JSON text is preceded by exactly one RS.
            // The sensible interpretation of degenerate inputs:
            //   - leading RS-RS (empty record before the first scalar): skip
            //   - repeated RSes between two scalars (empty intermediate
            //     record): skip the empty record, both scalars reported
            //   - trailing bare RS with no payload: skip, no phantom doc
            // Layout: RS(0) RS(1) 1(2) LF(3) RS(4) RS(5) RS(6) 2(7) LF(8) RS(9)
            auto input = "\x1e\x1e" "1\n" "\x1e\x1e\x1e" "2\n" "\x1e"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::json_sequence).get(stream));
            int64_t expected[] = {1, 2};
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < 2);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, expected[i]);
                i++;
            }
            ASSERT_EQUAL(i, size_t(2));
            return true;
        }()));

        TEST_SUCCEED();
    }

    bool comma_delimited_tests() {
        TEST_START();
        ondemand::parser parser;
        ondemand::document_stream stream;

        SUBTEST("basic comma-separated objects", ([&]() {
            auto input = R"({"a":1},{"b":2},{"c":3})"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            const char* keys[] = {"a", "b", "c"};
            int64_t expected[] = {1, 2, 3};
            size_t count = 0;
            for (auto doc : stream) {
                ASSERT_SUCCESS(doc.error());
                int64_t value;
                ASSERT_SUCCESS(doc[keys[count]].get(value));
                ASSERT_EQUAL(value, expected[count]);
                count++;
            }
            ASSERT_EQUAL(count, size_t(3));
            return true;
        }()));

        SUBTEST("comma-separated with whitespace", ([&]() {
            auto input = R"({"a":1} , {"b":2} , {"c":3})"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(3));
            return true;
        }()));

        SUBTEST("comma-separated arrays", ([&]() {
            auto input = R"([1,2],[3,4],[5,6])"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(3));
            return true;
        }()));

        SUBTEST("mixed document types", ([&]() {
            auto input = R"({"a":1},[2,3],"string",42,true,null)"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(6));
            return true;
        }()));

        SUBTEST("nested commas preserved", ([&]() {
            auto input = R"({"a":[1,2,3]},{"b":{"c":4,"d":5}})"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            auto it = stream.begin();
            // First doc: {"a":[1,2,3]}
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                ondemand::array arr;
                ASSERT_SUCCESS(doc["a"].get_array().get(arr));
                size_t arr_count = 0;
                for (auto elem : arr) { (void)elem; arr_count++; }
                ASSERT_EQUAL(arr_count, size_t(3));
            }
            ++it;
            // Second doc: {"b":{"c":4,"d":5}}
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                ondemand::object b_obj;
                ASSERT_SUCCESS(doc["b"].get_object().get(b_obj));
                int64_t c_val, d_val;
                ASSERT_SUCCESS(b_obj["c"].get(c_val));
                ASSERT_SUCCESS(b_obj["d"].get(d_val));
                ASSERT_EQUAL(c_val, int64_t(4));
                ASSERT_EQUAL(d_val, int64_t(5));
            }
            return true;
        }()));

        SUBTEST("single document no comma", ([&]() {
            auto input = R"({"a":1})"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(1));
            return true;
        }()));

        SUBTEST("current_index points to JSON value", ([&]() {
            // Layout: {(0) "(1) a(2) "(3) :(4) 1(5) }(6) ,(7) {(8) ...
            auto input = R"({"a":1},{"b":2})"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            auto it = stream.begin();
            ASSERT_EQUAL(it.current_index(), size_t(0));  // First { at position 0
            ++it;
            ASSERT_EQUAL(it.current_index(), size_t(8));  // Second { at position 8
            return true;
        }()));

        SUBTEST("source returns correct document slice", ([&]() {
            auto input = R"([1,2,3],{"a":1})"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            auto it = stream.begin();
            ASSERT_EQUAL(it.source(), std::string_view("[1,2,3]"));
            ++it;
            ASSERT_EQUAL(it.source(), std::string_view("{\"a\":1}"));
            return true;
        }()));

        SUBTEST("multibatch current_index and source", ([&]() {
            auto input = R"({"a":1}, {"b":2})"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, 10, simdjson::stream_format::comma_delimited).get(stream));
            auto it = stream.begin();
            ASSERT_EQUAL(it.current_index(), size_t(0));
            ASSERT_EQUAL(it.source(), std::string_view("{\"a\":1}"));
            ++it;
            ASSERT_EQUAL(it.current_index(), size_t(9));
            ASSERT_EQUAL(it.source(), std::string_view("{\"b\":2}"));
            return true;
        }()));

        SUBTEST("small batch reports capacity", ([&]() {
            std::string comma_input = "  [";
            for (size_t i = 0; i < 2000; i++) {
                comma_input += '1';
                comma_input += (i + 1 < 2000 ? ',' : ']');
            }
            auto input = simdjson::padded_string(comma_input);
            ASSERT_SUCCESS(parser.iterate_many(input, 1024, simdjson::stream_format::comma_delimited).get(stream));
            auto it = stream.begin();
            ASSERT_ERROR(it.error(), CAPACITY);
            return true;
        }()));

        SUBTEST("scalar quintet 1,2,\"x\",true,null", ([&]() {
            // Five comma-delimited scalars: number, number, string, true, null.
            // Layout: 1(0) ,(1) 2(2) ,(3) "(4) x(5) "(6) ,(7) t(8) r(9) u(10) e(11) ,(12) n(13) u(14) l(15) l(16)
            //
            // Note on source(): the comma_delimited filter strips root-level
            // commas from structural_indexes but the bytes remain in the
            // buffer. source() for a scalar slices [current_index,
            // next_doc_index) and strips trailing whitespace; trailing
            // delimiter is stripped for consistency with json_sequence. The
            // assertions below lock down current_index() and parsed values
            // strictly, and source() returns the JSON value without trailing
            // delimiter.
            auto input = R"(1,2,"x",true,null)"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            auto it = stream.begin();

            // doc 0: 1
            ASSERT_EQUAL(it.current_index(), size_t(0));
            ASSERT_EQUAL(it.source(), std::string_view("1"));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, int64_t(1));
            }
            ++it;

            // doc 1: 2
            ASSERT_EQUAL(it.current_index(), size_t(2));
            ASSERT_EQUAL(it.source(), std::string_view("2"));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, int64_t(2));
            }
            ++it;

            // doc 2: "x"
            ASSERT_EQUAL(it.current_index(), size_t(4));
            ASSERT_EQUAL(it.source(), std::string_view("\"x\""));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                std::string_view sv; ASSERT_SUCCESS(doc.get_string().get(sv));
                ASSERT_EQUAL(sv, std::string_view("x"));
            }
            ++it;

            // doc 3: true
            ASSERT_EQUAL(it.current_index(), size_t(8));
            ASSERT_EQUAL(it.source(), std::string_view("true"));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                bool v; ASSERT_SUCCESS(doc.get_bool().get(v));
                ASSERT_TRUE(v);
            }
            ++it;

            // doc 4: null (last doc, no trailing comma in source either way)
            ASSERT_EQUAL(it.current_index(), size_t(13));
            ASSERT_EQUAL(it.source(), std::string_view("null"));
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                bool is_null;
                ASSERT_SUCCESS(doc.is_null().get(is_null));
                ASSERT_TRUE(is_null);
            }
            return true;
        }()));

        SUBTEST("scalar quintet multibatch (small batch_size)", ([&]() {
            // Same input as the scalar quintet test, but batch_size=8 forces
            // the stream through multiple stage1 invocations. Behavior must
            // match the single-batch case for current_index.
            auto input = R"(1,2,"x",true,null)"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, 8, simdjson::stream_format::comma_delimited).get(stream));
            size_t count = 0;
            const size_t expected_idx[5] = {0, 2, 4, 8, 13};
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc = *it;
                ASSERT_SUCCESS(doc.error());
                ASSERT_TRUE(count < 5);
                ASSERT_EQUAL(it.current_index(), expected_idx[count]);
                count++;
            }
            ASSERT_EQUAL(count, size_t(5));
            return true;
        }()));

        SUBTEST("large synthetic scalar stream multibatch", ([&]() {
            // Stress the windowing / multi-stage1 path with 256 comma-
            // delimited scalar documents rotating through all four scalar
            // types. A small batch_size (64) forces ~20 stage1 invocations
            // over ~1.3 KB of input. Every document must parse and appear
            // in order.
            constexpr size_t N = 256;
            std::string bytes;
            for (size_t i = 0; i < N; i++) {
                if (i > 0) { bytes += ','; }
                switch (i % 4) {
                    case 0: bytes += std::to_string(i); break;
                    case 1: bytes += (i & 1) ? "true" : "false"; break;
                    case 2: bytes += "\"s" + std::to_string(i) + "\""; break;
                    case 3: bytes += "null"; break;
                }
            }
            auto input = simdjson::padded_string(bytes);
            ASSERT_SUCCESS(parser.iterate_many(input, 64, simdjson::stream_format::comma_delimited).get(stream));
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < N);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                switch (i % 4) {
                    case 0: {
                        int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                        ASSERT_EQUAL(v, int64_t(i));
                        break;
                    }
                    case 1: {
                        bool v; ASSERT_SUCCESS(doc.get_bool().get(v));
                        ASSERT_EQUAL(v, bool(i & 1));
                        break;
                    }
                    case 2: {
                        std::string_view v; ASSERT_SUCCESS(doc.get_string().get(v));
                        std::string want = "s" + std::to_string(i);
                        ASSERT_EQUAL(v, std::string_view(want));
                        break;
                    }
                    case 3: {
                        bool is_null;
                        ASSERT_SUCCESS(doc.is_null().get(is_null));
                        ASSERT_TRUE(is_null);
                        break;
                    }
                }
                i++;
            }
            ASSERT_EQUAL(i, N);
            return true;
        }()));

        SUBTEST("large synthetic scalar stream multibatch with separator noise", ([&]() {
            // Same as the large stress test, but with a leading comma,
            // extra commas sprinkled every 5 documents, and two trailing
            // commas. The comma_delimited filter is lenient about
            // degenerate separators, so this test is STRICT: exactly N
            // documents must still come out, in order, with correct
            // values.
            constexpr size_t N = 256;
            std::string bytes;
            bytes += ',';  // leading comma
            for (size_t i = 0; i < N; i++) {
                if (i > 0) { bytes += ','; }
                if (i % 5 == 0 && i > 0) { bytes += ','; }  // extra comma
                switch (i % 4) {
                    case 0: bytes += std::to_string(i); break;
                    case 1: bytes += (i & 1) ? "true" : "false"; break;
                    case 2: bytes += "\"s" + std::to_string(i) + "\""; break;
                    case 3: bytes += "null"; break;
                }
            }
            bytes += ",,";  // trailing commas
            auto input = simdjson::padded_string(bytes);
            ASSERT_SUCCESS(parser.iterate_many(input, 64, simdjson::stream_format::comma_delimited).get(stream));
            size_t i = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(i < N);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                switch (i % 4) {
                    case 0: {
                        int64_t v; ASSERT_SUCCESS(doc.get_int64().get(v));
                        ASSERT_EQUAL(v, int64_t(i));
                        break;
                    }
                    case 1: {
                        bool v; ASSERT_SUCCESS(doc.get_bool().get(v));
                        ASSERT_EQUAL(v, bool(i & 1));
                        break;
                    }
                    case 2: {
                        std::string_view v; ASSERT_SUCCESS(doc.get_string().get(v));
                        std::string want = "s" + std::to_string(i);
                        ASSERT_EQUAL(v, std::string_view(want));
                        break;
                    }
                    case 3: {
                        bool is_null;
                        ASSERT_SUCCESS(doc.is_null().get(is_null));
                        ASSERT_TRUE(is_null);
                        break;
                    }
                }
                i++;
            }
            ASSERT_EQUAL(i, N);
            return true;
        }()));

        SUBTEST("leading/trailing/repeated commas around scalars", ([&]() {
            // Comma-delimited filter is expected to be lenient: leading
            // commas, trailing commas, and repeated commas between scalars
            // all collapse to single separators. The three real scalars
            // (1, 2, "x") must be reported with no phantom documents.
            // Layout: ,(0) 1(1) ,(2) ,(3) 2(4) ,(5) ,(6) "(7) x(8) "(9) ,(10) ,(11)
            auto input = R"(,1,,2,,"x",,)"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited).get(stream));
            size_t count = 0;
            int64_t i1 = -1, i2 = -1;
            std::string_view sx;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                if (count == 0) { ASSERT_SUCCESS(doc.get_int64().get(i1)); }
                else if (count == 1) { ASSERT_SUCCESS(doc.get_int64().get(i2)); }
                else if (count == 2) { ASSERT_SUCCESS(doc.get_string().get(sx)); }
                count++;
            }
            ASSERT_EQUAL(count, size_t(3));
            ASSERT_EQUAL(i1, int64_t(1));
            ASSERT_EQUAL(i2, int64_t(2));
            ASSERT_EQUAL(sx, std::string_view("x"));
            return true;
        }()));

        // -------- stream_format::comma_delimited_array --------
        // The comma_delimited_array mode strips the outer [ ] (plus any
        // surrounding JSON whitespace) and then delegates to comma_delimited.

        SUBTEST("comma_delimited_array basic [1,2,3]", ([&]() {
            auto input = R"([1,2,3])"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream));
            size_t count = 0;
            int64_t got[3] = {0, 0, 0};
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(count < 3);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                ASSERT_SUCCESS(doc.get_int64().get(got[count]));
                count++;
            }
            ASSERT_EQUAL(count, size_t(3));
            ASSERT_EQUAL(got[0], int64_t(1));
            ASSERT_EQUAL(got[1], int64_t(2));
            ASSERT_EQUAL(got[2], int64_t(3));
            return true;
        }()));

        SUBTEST("comma_delimited_array mixed scalar types", ([&]() {
            auto input = R"([1, "a", true, null, {"x":1}])"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream));
            size_t count = 0;
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); count++; }
            ASSERT_EQUAL(count, size_t(5));
            return true;
        }()));

        SUBTEST("comma_delimited_array empty []", ([&]() {
            auto input = R"([])"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream));
            size_t count = 0;
            for (auto doc : stream) { (void)doc; count++; }
            ASSERT_EQUAL(count, size_t(0));
            return true;
        }()));

        SUBTEST("comma_delimited_array empty with interior whitespace [ ]", ([&]() {
            auto input = "[  \t\n]"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream));
            size_t count = 0;
            for (auto doc : stream) { (void)doc; count++; }
            ASSERT_EQUAL(count, size_t(0));
            return true;
        }()));

        SUBTEST("comma_delimited_array surrounding whitespace stripped", ([&]() {
            // All four JSON whitespace characters before the '[' and after
            // the ']'.
            auto input = " \t\n\r[ 1, 2, 3 ] \t\n\r"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream));
            size_t count = 0;
            int64_t sum = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v;
                ASSERT_SUCCESS(doc.get_int64().get(v));
                sum += v;
                count++;
            }
            ASSERT_EQUAL(count, size_t(3));
            ASSERT_EQUAL(sum, int64_t(6));
            return true;
        }()));

        SUBTEST("comma_delimited_array nested commas preserved", ([&]() {
            auto input = R"([{"a":1,"b":2},{"c":[3,4,5]}])"_padded;
            ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream));
            auto it = stream.begin();
            // doc 0: {"a":1,"b":2}
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                int64_t a, b;
                ASSERT_SUCCESS(doc["a"].get(a));
                ASSERT_SUCCESS(doc["b"].get(b));
                ASSERT_EQUAL(a, int64_t(1));
                ASSERT_EQUAL(b, int64_t(2));
            }
            ++it;
            // doc 1: {"c":[3,4,5]}
            {
                ondemand::document_reference doc;
                ASSERT_SUCCESS((*it).get(doc));
                ondemand::array arr;
                ASSERT_SUCCESS(doc["c"].get_array().get(arr));
                size_t arr_count = 0;
                for (auto e : arr) { (void)e; arr_count++; }
                ASSERT_EQUAL(arr_count, size_t(3));
            }
            return true;
        }()));

        SUBTEST("comma_delimited_array missing leading bracket is TAPE_ERROR", ([&]() {
            auto input = R"(1,2,3)"_padded;
            auto err = parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream);
            ASSERT_ERROR(err, simdjson::TAPE_ERROR);
            return true;
        }()));

        SUBTEST("comma_delimited_array missing trailing bracket is TAPE_ERROR", ([&]() {
            auto input = R"([1,2,3)"_padded;
            auto err = parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream);
            ASSERT_ERROR(err, simdjson::TAPE_ERROR);
            return true;
        }()));

        SUBTEST("comma_delimited_array empty input is TAPE_ERROR", ([&]() {
            auto input = ""_padded;
            auto err = parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream);
            ASSERT_ERROR(err, simdjson::TAPE_ERROR);
            return true;
        }()));

        SUBTEST("comma_delimited_array whitespace-only input is TAPE_ERROR", ([&]() {
            auto input = "   \t\n"_padded;
            auto err = parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE, simdjson::stream_format::comma_delimited_array).get(stream);
            ASSERT_ERROR(err, simdjson::TAPE_ERROR);
            return true;
        }()));

        SUBTEST("comma_delimited_array multibatch large array", ([&]() {
            // Generate [0,1,2,...,N-1] and iterate with a small batch_size
            // so the stream runs stage1 across many windows. All N values
            // must come out in order with no phantom documents.
            constexpr size_t N = 256;
            std::string bytes = "[";
            for (size_t i = 0; i < N; i++) {
                if (i > 0) { bytes += ','; }
                bytes += std::to_string(i);
            }
            bytes += "]";
            auto input = simdjson::padded_string(bytes);
            ASSERT_SUCCESS(parser.iterate_many(input, 64, simdjson::stream_format::comma_delimited_array).get(stream));
            size_t count = 0;
            for (auto it = stream.begin(); it != stream.end(); ++it) {
                auto doc_res = *it;
                ASSERT_SUCCESS(doc_res.error());
                ASSERT_TRUE(count < N);
                ondemand::document_reference doc;
                ASSERT_SUCCESS(doc_res.get(doc));
                int64_t v;
                ASSERT_SUCCESS(doc.get_int64().get(v));
                ASSERT_EQUAL(v, int64_t(count));
                count++;
            }
            ASSERT_EQUAL(count, N);
            return true;
        }()));

        TEST_SUCCEED();
    }

#if SIMDJSON_STATIC_REFLECTION
    // A simple type whose deserialization is generated by C++26 static
    // reflection. No tag_invoke is provided on purpose.
    struct ReflCar {
        std::string make{};
        std::string model{};
        int64_t year{};
        std::vector<double> tire_pressure{};
        bool operator==(const ReflCar &other) const {
            return make == other.make && model == other.model &&
                   year == other.year && tire_pressure == other.tire_pressure;
        }
    };

    static const std::vector<ReflCar> expected_refl_cars = {
        {"Toyota", "Camry",  2018, {40.1, 39.9}},
        {"Kia",    "Soul",   2012, {30.1, 31.0}},
        {"Toyota", "Tercel", 1999, {29.8, 30.0}},
    };

    static bool check_refl_cars(const std::vector<ReflCar> &cars) {
        ASSERT_EQUAL(cars.size(), expected_refl_cars.size());
        for (size_t i = 0; i < cars.size(); i++) {
            ASSERT_TRUE(cars[i] == expected_refl_cars[i]);
        }
        return true;
    }

    bool reflection_whitespace_delimited_stream() {
        TEST_START();
        auto json = R"( { "make": "Toyota", "model": "Camry",  "year": 2018,
                          "tire_pressure": [ 40.1, 39.9 ] }
                        { "make": "Kia",    "model": "Soul",   "year": 2012,
                          "tire_pressure": [ 30.1, 31.0 ] }
                        { "make": "Toyota", "model": "Tercel", "year": 1999,
                          "tire_pressure": [ 29.8, 30.0 ] } )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json, ondemand::DEFAULT_BATCH_SIZE,
                                           simdjson::stream_format::whitespace_delimited).get(stream));
        std::vector<ReflCar> cars;
        for (auto doc : stream) {
            ReflCar c;
            ASSERT_SUCCESS(doc.get<ReflCar>().get(c));
            cars.push_back(std::move(c));
        }
        if (!check_refl_cars(cars)) { return false; }
        TEST_SUCCEED();
    }

    bool reflection_comma_delimited_stream() {
        TEST_START();
        auto json = R"( { "make": "Toyota", "model": "Camry",  "year": 2018,
                          "tire_pressure": [ 40.1, 39.9 ] },
                        { "make": "Kia",    "model": "Soul",   "year": 2012,
                          "tire_pressure": [ 30.1, 31.0 ] },
                        { "make": "Toyota", "model": "Tercel", "year": 1999,
                          "tire_pressure": [ 29.8, 30.0 ] } )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json, ondemand::DEFAULT_BATCH_SIZE,
                                           simdjson::stream_format::comma_delimited).get(stream));
        std::vector<ReflCar> cars;
        for (auto doc : stream) {
            ReflCar c;
            ASSERT_SUCCESS(doc.get<ReflCar>().get(c));
            cars.push_back(std::move(c));
        }
        if (!check_refl_cars(cars)) { return false; }
        TEST_SUCCEED();
    }

    bool reflection_comma_delimited_array_stream() {
        TEST_START();
        auto json = R"( [ { "make": "Toyota", "model": "Camry",  "year": 2018,
                            "tire_pressure": [ 40.1, 39.9 ] },
                          { "make": "Kia",    "model": "Soul",   "year": 2012,
                            "tire_pressure": [ 30.1, 31.0 ] },
                          { "make": "Toyota", "model": "Tercel", "year": 1999,
                            "tire_pressure": [ 29.8, 30.0 ] } ] )"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json, ondemand::DEFAULT_BATCH_SIZE,
                                           simdjson::stream_format::comma_delimited_array).get(stream));
        std::vector<ReflCar> cars;
        for (auto doc : stream) {
            ReflCar c;
            ASSERT_SUCCESS(doc.get<ReflCar>().get(c));
            cars.push_back(std::move(c));
        }
        if (!check_refl_cars(cars)) { return false; }
        TEST_SUCCEED();
    }

    bool reflection_json_sequence_stream() {
        TEST_START();
        // Build the input with RS (0x1E) prefix and LF (0x0A) trailer
        // for each document, per RFC 7464.
        std::string input_str;
        auto append = [&](std::string_view doc) {
            input_str += '\x1e';
            input_str += doc;
            input_str += '\x0a';
        };
        append(R"({ "make": "Toyota", "model": "Camry",  "year": 2018, "tire_pressure": [ 40.1, 39.9 ] })");
        append(R"({ "make": "Kia",    "model": "Soul",   "year": 2012, "tire_pressure": [ 30.1, 31.0 ] })");
        append(R"({ "make": "Toyota", "model": "Tercel", "year": 1999, "tire_pressure": [ 29.8, 30.0 ] })");
        simdjson::padded_string input(input_str);

        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(input, ondemand::DEFAULT_BATCH_SIZE,
                                           simdjson::stream_format::json_sequence).get(stream));
        std::vector<ReflCar> cars;
        for (auto doc : stream) {
            ReflCar c;
            ASSERT_SUCCESS(doc.get<ReflCar>().get(c));
            cars.push_back(std::move(c));
        }
        if (!check_refl_cars(cars)) { return false; }
        TEST_SUCCEED();
    }

    bool reflection_stream_tests() {
        return reflection_whitespace_delimited_stream() &&
               reflection_comma_delimited_stream() &&
               reflection_comma_delimited_array_stream() &&
               reflection_json_sequence_stream();
    }
#endif // SIMDJSON_STATIC_REFLECTION

    // A smaller batch_size must reuse the buffers rather than reallocate.
    bool shrinking_batch_size_reuses_buffers() {
        TEST_START();
        auto json = R"({"a":1}
{"a":2}
{"a":3}
)"_padded;
        ondemand::parser parser;
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(json, 4096).get(stream));
        for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); }
        ASSERT_EQUAL(parser.capacity(), 4096);
        for (size_t batch : {2048, 1024, 999, 64}) {
            ASSERT_SUCCESS(parser.iterate_many(json, batch).get(stream));
            for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); }
            ASSERT_EQUAL(parser.capacity(), 4096);
        }
        ASSERT_SUCCESS(parser.iterate_many(json, 8192).get(stream));
        for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); }
        ASSERT_EQUAL(parser.capacity(), 8192);
        TEST_SUCCEED();
    }

    // With threads, every other batch is parsed by the stream's own parser,
    // which is then swapped with the caller's: it must use the caller's
    // settings, and the caller's parser must keep them after the stream.
    // Issue #3159: moving to or from a stream whose stage 1 thread is busy.
    bool move_started_stream() {
        TEST_START();
        std::string json;
        for (int i = 0; i < 300; i++) {
            json.append("{\"id\":").append(std::to_string(i)).append(",\"pad\":\"xxxxxxxxxxxxxxxx\"}\n");
        }
        auto input = padded_string(json);
        ondemand::parser parser;
        for (int round = 0; round < 500; round++) {
            ondemand::document_stream stream;
            ASSERT_SUCCESS(parser.iterate_many(input, 256).get(stream));
            auto it = stream.begin();
            ondemand::document_reference doc;
            int64_t id;
            ASSERT_SUCCESS((*it).get(doc));
            ASSERT_SUCCESS(doc["id"].get_int64().get(id));
            ASSERT_EQUAL(id, 0);
            if (round % 2 == 0) {
                stream = ondemand::document_stream();
            } else {
                ondemand::document_stream moved(std::move(stream));
            }
        }
        TEST_SUCCEED();
    }

    bool iterate_many_threaded_parser_settings() {
        TEST_START();
        // Each document is nested deeper than DEFAULT_MAX_DEPTH and fills a batch.
        std::string json;
        for (size_t i = 0; i < 4; i++) {
            json += std::string(1500, '[') + std::string(1500, ']') + "\n";
        }
        auto input = padded_string(json);
        ondemand::parser parser;
        parser.set_max_capacity(1 << 20);
        ASSERT_SUCCESS(parser.allocate(4096, 2048));
        ondemand::document_stream stream;
        ASSERT_SUCCESS(parser.iterate_many(input, 4096).get(stream));
        size_t count = 0;
        for (auto doc : stream) {
            ondemand::array arr;
            ASSERT_SUCCESS(doc.get_array().get(arr));
            for (size_t depth = 1; depth < 1500; depth++) {
                ASSERT_SUCCESS(arr.at(0).get_array().get(arr));
            }
            count++;
        }
        ASSERT_EQUAL(count, 4);
        ASSERT_EQUAL(parser.max_depth(), 2048);
        ASSERT_EQUAL(parser.max_capacity(), 1 << 20);
        // A max_depth below the default is kept as well.
        auto two_docs = R"([1] [2])"_padded;
        ondemand::parser shallow_parser;
        ASSERT_SUCCESS(shallow_parser.allocate(4096, 8));
        ASSERT_SUCCESS(shallow_parser.iterate_many(two_docs, 4096).get(stream));
        for (auto doc : stream) { ASSERT_SUCCESS(doc.error()); }
        ASSERT_EQUAL(shallow_parser.max_depth(), 8);
        TEST_SUCCEED();
    }

    // structural_indexes[] is relative to batch_start while current_index() is
// absolute, so source() used to underflow on every batch after the first.
bool source_across_batches() {
  TEST_START();
  std::string raw;
  for (int k = 0; k < 200; k++) { raw += std::to_string(100000 + k); raw += "\n"; }
  auto input = simdjson::padded_string(raw);
  ondemand::parser parser;
  ondemand::document_stream stream;
  ASSERT_SUCCESS(parser.iterate_many(input, 64).get(stream));
  size_t count = 0;
  for (auto it = stream.begin(); it != stream.end(); ++it) {
    auto doc = *it;
    ASSERT_SUCCESS(doc.error());
    std::string_view src = it.source();
    ASSERT_TRUE(it.current_index() <= input.size());
    ASSERT_TRUE(src.size() <= input.size() - it.current_index());
    ASSERT_EQUAL(src, std::to_string(100000 + count));
    count++;
  }
  ASSERT_EQUAL(count, size_t(200));
  TEST_SUCCEED();
}

bool run() {
        return
            shrinking_batch_size_reuses_buffers() &&
            iterate_many_threaded_parser_settings() &&
            move_started_stream() &&
            stream_stops_after_fatal_error() &&
#if SIMDJSON_STATIC_REFLECTION
            reflection_stream_tests() &&
#endif
            json_sequence_tests() &&
            truncated_bytes_filtered_formats() &&
            json_sequence_string_record_at_batch_end() &&
            comma_delimited_scalar_before_string_at_batch_end() &&
            comma_delimited_tests() &&
            stdstring_with_format() &&
            issue2181() &&
            issue2170() &&
            issue_non_ascii_separator_source() &&
            issue2137() &&
            skipbom() &&
            source_across_batches() &&
            issue1977() &&
            string_with_trailing() &&
            uint64_with_trailing() &&
            int64_with_trailing() &&
            uint32_with_trailing() &&
            int32_with_trailing() &&
            bool_with_trailing() &&
            null_with_trailing() &&
            truncated_utf8() &&
            issue1729() &&
            fuzzaccess() &&
            issue1683() &&
            issue1668() &&
            issue1668_long() &&
            simple_document_iteration() &&
            simple_document_iteration_multiple_batches() &&
            simple_document_iteration_with_parsing() &&
            simple_document_iteration_advance() &&
            atoms_json() &&
            doc_index() &&
            doc_index_multiple_batches() &&
            source_test() &&
            source_after_partial_read() &&
            source_on_capacity_error() &&
            string_document_with_colon_in_padding() &&
            source_of_unclosed_last_document() &&
            truncated() &&
            truncated_complete_docs() &&
            truncated_empty_stream_reused_parser() &&
            truncated_unclosed_string() &&
            unfinished_document_at_batch_end() &&
            complete_document_before_next_batch_punctuation() &&
            json_sequence_unfinished_document_at_batch_end() &&
            json_sequence_truncated_last_record() &&
            unbalanced_document_at_batch_end() &&
            stream_does_not_read_past_batch() &&
            small_window() &&
            large_window() &&
            whitespace_only_middle_batch() &&
            white_space_before_string_cut_by_batch() &&
            white_space_before_document_cut_by_comma_delimited_batch() &&
            commas_only_batch_before_string_cut_by_comma_delimited_batch() &&
            test_leading_spaces() &&
            test_crazy_leading_spaces() &&
            adversarial_single_document() &&
            adversarial_single_document_array() &&
            document_stream_test() &&
            document_stream_utf8_test() &&
            delimited_partial_read() &&
            delimited_full_read() &&
            newline_delimited_edge_cases() &&
            newline_delimited_scalars() &&
            raw_json_of_scalar_documents() &&
            raw_json_ends_on_the_document() &&
            document_before_stray_comma_or_colon() &&
            stray_colon_is_not_a_document() &&
            deep_array_element_respects_parser_depth() &&
            small_max_depth_keeps_nested_document() &&
            raw_json_token_in_truncated_last_document() &&
            newline_delimited_agrees_with_default() &&
            stress_data_race() &&
            stress_data_race_with_error() &&
            true;
    }

} // document_stream_tests

int main (int argc, char *argv[]) {
    return test_main(argc, argv, document_stream_tests::run);
}
