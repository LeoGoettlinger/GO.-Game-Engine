/**************************************************************************/
/*  standalone_guardrails.cpp                                             */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

// GO. Game Engine — Copyright (c) 2026 SampleCraft / GO. contributors
// SPDX-License-Identifier: MIT
//
// Standalone test runner for the Godot-independent guardrail logic.
// Compiled by misc/scripts/go_run_guardrails.py on every PR.

#include "go_agentics_path.h"
#include "go_agentics_tools.h"
#include "go_auto_commit.h"
#include "go_chat_history.h"
#include "go_commit_message.h"
#include "go_git_lfs.h"
#include "go_git_remote.h"
#include "go_kilo_models.h"
#include "go_suite_core.h"
#include "go_system_git.h"

#include <algorithm>
#include <iostream>
#include <string>

namespace {

int failures = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::cerr << "FAIL " << __LINE__ << ": " #condition << std::endl; \
			failures++; \
		} \
	} while (false)

#define CHECK_EQ(actual, expected) \
	do { \
		const auto _actual = (actual); \
		const auto _expected = (expected); \
		if (!(_actual == _expected)) { \
			std::cerr << "FAIL " << __LINE__ << ": " #actual << " == " #expected \
					  << " (got '" << _actual << "', expected '" << _expected << "')" \
					  << std::endl; \
			failures++; \
		} \
	} while (false)

void test_remote_parser() {
	using namespace go;
	const GitRemoteInfo codeberg = parse_remote("https://codeberg.org/knut/foobar.git/");
	CHECK(codeberg.valid);
	CHECK_EQ(host_name(codeberg.host_kind), std::string("codeberg"));
	CHECK_EQ(codeberg.owner, std::string("knut"));
	CHECK_EQ(codeberg.repo, std::string("foobar"));
	CHECK_EQ(codeberg.protocol, std::string("https"));
	CHECK_EQ(codeberg.web_url, std::string("https://codeberg.org/knut/foobar"));

	const GitRemoteInfo github = parse_remote("git@github.com:SampleCraft/GO.-Game-Engine.git");
	CHECK(github.valid);
	CHECK_EQ(host_name(github.host_kind), std::string("github"));
	CHECK_EQ(github.owner, std::string("SampleCraft"));
	CHECK_EQ(github.repo, std::string("GO.-Game-Engine"));
	CHECK_EQ(github.protocol, std::string("ssh"));

	const GitRemoteInfo gitlab = parse_remote("ssh://git@gitlab.com:2222/group/sub/repo.git");
	CHECK(gitlab.valid);
	CHECK_EQ(host_name(gitlab.host_kind), std::string("gitlab"));
	CHECK_EQ(gitlab.owner, std::string("group/sub"));
	CHECK_EQ(gitlab.repo, std::string("repo"));
	CHECK_EQ(gitlab.port, std::string("2222"));
	CHECK_EQ(gitlab.protocol, std::string("ssh"));

	const GitRemoteInfo custom = parse_remote("https://git.example.com:8443/team/project.git");
	CHECK(custom.valid);
	CHECK_EQ(host_name(custom.host_kind), std::string("custom"));
	CHECK_EQ(custom.web_url, std::string("https://git.example.com:8443/team/project"));

	const GitRemoteInfo local = parse_remote("/srv/git/test.git");
	CHECK(local.valid);
	CHECK_EQ(host_name(local.host_kind), std::string("local"));
	CHECK(local.web_url.empty());

	const GitRemoteInfo file_url = parse_remote("file:///srv/git/test.git");
	CHECK(file_url.valid);
	CHECK_EQ(host_name(file_url.host_kind), std::string("local"));

	const GitRemoteInfo credential = parse_remote("https://user:token@github.com/owner/repo.git");
	CHECK(!credential.valid);
	CHECK(!credential.error.empty());
	CHECK(!is_safe_remote_url("https://host/repo.git?token=abcdef"));

	CHECK_EQ(build_remote_url(GitHost::CODEBERG, "knut", "foobar", "https"), std::string("https://codeberg.org/knut/foobar.git"));
	CHECK_EQ(build_remote_url(GitHost::CODEBERG, "knut", "foobar", "ssh"), std::string("git@codeberg.org:knut/foobar.git"));
	CHECK_EQ(build_remote_url(GitHost::GITHUB, "../evil", "repo", "https"), std::string(""));
	CHECK_EQ(host_create_url(GitHost::CODEBERG), std::string("https://codeberg.org/repo/create"));
}

void test_path_guardrails() {
	using namespace go;
	CHECK(is_safe_res_path("res://scripts/player.gd", PathOperation::WRITE));
	CHECK(is_safe_res_path("res://", PathOperation::READ));
	for (const char *path : { "res://.GIT/config", "res://.GoDoT/cache", "res://addons/.GIT/config", "res://.git./config", "res://.git /config", "res://GODOT~1/cache", "res://NUL.txt", "res://CoN", "res://com1.gd", "res://LPT9.log", "res://COM¹.txt", "res://.gıt/config" }) {
		CHECK(!is_safe_res_path(path, PathOperation::READ));
		CHECK(!is_safe_res_path(path, PathOperation::WRITE));
	}
	CHECK(looks_like_secret_content("api_key = \"fixture-only-not-a-real-key\""));
	CHECK(looks_like_secret_content("-----BEGIN PRIVATE KEY-----\nfixture\n-----END PRIVATE KEY-----"));
	CHECK(!looks_like_secret_content("extends Node\nvar speed = 100\n"));
	CHECK(!is_safe_res_path("res://../secret.txt", PathOperation::READ));
	CHECK(!is_safe_res_path("res://scripts/../player.gd", PathOperation::WRITE));
	CHECK(!is_safe_res_path("/etc/passwd", PathOperation::READ));
	CHECK(!is_safe_res_path("C:\\Windows\\System32\\config", PathOperation::READ));
	CHECK(!is_safe_res_path("user://secret.txt", PathOperation::READ));
	CHECK(!is_safe_res_path("res://.git/config", PathOperation::WRITE));
	CHECK(!is_safe_res_path("res://.godot/imported/x", PathOperation::READ));
	CHECK(!is_safe_res_path("res://addons/plugin/.git/config", PathOperation::WRITE));

	const SymlinkMap unsafe_symlinks = { { "assets/link.png", "/tmp/outside.png" } };
	CHECK(!is_safe_res_path("res://assets/link.png", PathOperation::READ, unsafe_symlinks));
	const SymlinkMap safe_symlinks = { { "assets/link.png", "res://textures/real.png" } };
	CHECK(is_safe_res_path("res://assets/link.png", PathOperation::READ, safe_symlinks));

	PathValidationResult result = validate_res_path("res:// scenes/hero.tscn ", PathOperation::READ);
	CHECK(result.ok);
	CHECK_EQ(result.relative, std::string(" scenes/hero.tscn"));
	CHECK_EQ(result.normalized, std::string("res:// scenes/hero.tscn"));
}

void test_git_reminder_policy() {
	go::GitStatus status;
	CHECK(!go::git_reminder_needed(status, 0, false, false));
	CHECK(!go::git_reminder_needed(status, 0, true, false));
	CHECK(!go::git_reminder_needed(status, 0, false, true));
	CHECK(go::git_reminder_needed(status, 0, true, true));
	status.behind = 3;
	CHECK(go::git_reminder_needed(status, 0, false, false));
	CHECK(!go::git_reminder_needed(status, 0, true, false));
	status.behind = 0;
	status.ahead = 2;
	CHECK(go::git_reminder_needed(status, 0, true, false));
	status.ahead = 0;
	status.has_changes = true;
	CHECK(go::git_reminder_needed(status, 0, true, false));
	status.has_changes = false;
	CHECK(go::git_reminder_needed(status, 1, true, false));
}

void test_agentics_tools() {
	using namespace go;
	std::string parse_error;
	const JsonValue definitions = parse_json(GoAgenticsTools::tool_definitions_json(), parse_error);
	CHECK(parse_error.empty());
	CHECK(definitions.type == JsonValue::Type::ARRAY);
	CHECK_EQ(definitions.array_value.size(), GoAgenticsTools::allowed_tool_names().size());
	CHECK(GoAgenticsTools::is_tool_allowed("read_file"));
	const auto scene_definitions = parse_json(GoAgenticsTools::tool_definitions_json(true), parse_error);
	CHECK(parse_error.empty());
	CHECK_EQ(scene_definitions.array_value.size(), size_t(37));
	CHECK(GoAgenticsTools::is_enabled_tool("read_file"));
	CHECK(GoAgenticsTools::is_enabled_tool("list_files"));
	CHECK(GoAgenticsTools::is_enabled_tool("search_text"));
	CHECK(GoAgenticsTools::is_enabled_tool("write_file"));
	CHECK(GoAgenticsTools::is_file_mutation("delete_file"));
	CHECK(!GoAgenticsTools::is_file_mutation("remove_node"));
	CHECK(GoAgenticsTools::is_enabled_tool("run_project"));
	CHECK(GoAgenticsTools::is_editor_action("run_project"));
	CHECK(GoAgenticsTools::is_editor_action("open_scene"));
	CHECK(!GoAgenticsTools::is_editor_action("read_file"));
	CHECK(GoAgenticsTools::is_enabled_tool("validate_script"));
	CHECK(!GoAgenticsTools::is_write_tool("validate_script"));
	CHECK(GoAgenticsTools::is_enabled_tool("get_project_setting"));
	CHECK(GoAgenticsTools::validate_arguments("read_file", R"({"path":"res://player.gd","start_line":2,"line_limit":10})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("read_file", R"({"path":"res://player.gd","line_limit":true})").empty());
	CHECK(GoAgenticsTools::is_scene_tool("remove_node"));
	CHECK(GoAgenticsTools::is_scene_tool("move_node"));
	CHECK(GoAgenticsTools::is_scene_tool("set_node_property"));
	CHECK(GoAgenticsTools::is_scene_tool("get_node_property"));
	CHECK(GoAgenticsTools::is_write_tool("move_node"));
	CHECK(GoAgenticsTools::validate_arguments("move_node", R"({"node_path":"Child","parent_path":"Parent","index":0})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("move_node", R"({"parent_path":"../outside"})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("move_node", R"({"parent_path":"/root"})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("move_node", R"({"parent_path":".","index":true})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("move_node", R"({"parent_path":".","index":-1})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("move_node", R"({"parent_path":".","index":1.5})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("move_node", R"({"parent_path":".","index":10001})").empty());
	CHECK(GoAgenticsTools::is_scene_tool("add_node"));
	CHECK(GoAgenticsTools::is_scene_tool("rename_node"));
	CHECK(!GoAgenticsTools::is_scene_tool("write_file"));
	CHECK(!GoAgenticsTools::is_scene_tool("auto_commit"));
	CHECK(!GoAgenticsTools::is_scene_tool("attach_script"));
	CHECK(!GoAgenticsTools::is_scene_tool("run_project"));
	CHECK(GoAgenticsTools::is_tool_allowed("auto_commit"));
	CHECK(GoAgenticsTools::is_write_tool("write_file"));
	CHECK(!GoAgenticsTools::is_write_tool("read_file"));
	CHECK(GoAgenticsTools::is_write_tool("open_scene"));
	CHECK(GoAgenticsTools::is_write_tool("run_project"));
	CHECK(!GoAgenticsTools::is_write_tool("validate_script"));
	CHECK(GoAgenticsTools::validate_arguments("read_file", R"({"path":"res://player.gd"})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("read_file", R"({"path":false})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("read_file", R"({"path":"res://player.gd","shell":"whoami"})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("write_file", R"({"path":"res://player.gd"})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("write_file", R"({"path":"res://../outside","content":"bad"})").empty());
	CHECK(GoAgenticsTools::validate_arguments("write_file", R"({"path":"res://player.gd","content":""})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("rename_node", R"({"node_path":"../Other","name":"Oops"})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("set_node_property", R"({"property":"visible","value":{}})").empty());
	CHECK(GoAgenticsTools::validate_arguments("set_node_property", R"({"property":"visible","value":true})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("run_project", R"({"path":"res://other"})").empty());
	CHECK(!GoAgenticsTools::validate_arguments("read_file", "[]").empty());
	CHECK(!GoAgenticsTools::validate_arguments("run_shell", "{}").empty());
	for (const JsonValue &definition : definitions.array_value) {
		const JsonValue *function = definition.get("function");
		CHECK(function != nullptr);
		if (function != nullptr) {
			const JsonValue *parameters = function->get("parameters");
			CHECK(parameters != nullptr);
			if (parameters != nullptr) {
				CHECK(parameters->get("additionalProperties") != nullptr);
				CHECK(!parameters->get("additionalProperties")->as_bool(true));
			}
		}
	}
	CHECK(!GoAgenticsTools::is_tool_allowed("run_shell"));
	CHECK(!GoAgenticsTools::is_tool_allowed("set_api_key"));
	CHECK(contains(GoAgenticsTools::validate_tool_path("res://player.gd", false), "\"ok\":true"));
	CHECK(contains(GoAgenticsTools::validate_tool_path("res://../secret", true), "\"ok\":false"));
	CHECK(contains(GoAgenticsTools::execute_tool("write_file", "{\"path\":\"res://.git/config\"}"), "\"ok\":false"));
}

void test_native_conversation() {
	using namespace go;
	std::string error;
	const std::string tools = R"([{"type":"function","function":{"name":"read_file","parameters":{"type":"object"}}}])";
	std::vector<GoKiloMessage> messages = {
		{ "user", "Read two files", {}, "" },
		{ "assistant", "", { { "call-a", "read_file", "{}" }, { "call-b", "read_file", "{}" } }, "" },
		{ "tool", "first file", {}, "call-a" },
		{ "tool", "second file", {}, "call-b" },
	};
	const std::string request = build_conversation_request_json(DEFAULT_FREE_MODEL, messages, true, tools, error);
	CHECK(error.empty());
	const JsonValue root = parse_json(request, error);
	CHECK(error.empty());
	const JsonValue *wire_messages = root.get("messages");
	CHECK(wire_messages != nullptr);
	if (wire_messages != nullptr && wire_messages->array_value.size() == 4) {
		const auto &wire = wire_messages->array_value;
		CHECK_EQ(wire[2].get("tool_call_id")->as_string(), std::string("call-a"));
		const auto &calls = wire[1].get("tool_calls")->array_value;
		CHECK_EQ(calls.size(), size_t(2));
		CHECK_EQ(calls[0].get("type")->as_string(), std::string("function"));
		CHECK_EQ(calls[0].get("function")->get("arguments")->as_string(), std::string("{}"));
	} else {
		CHECK(false);
	}
	const auto fallback = json_tool_conversation(messages, error);
	CHECK(error.empty());
	CHECK_EQ(fallback.size(), size_t(4));
	if (fallback.size() == 4) {
		CHECK(fallback[1].tool_calls.empty());
		CHECK_EQ(fallback[2].role, std::string("user"));
		CHECK(fallback[2].tool_call_id.empty());
		CHECK(contains(fallback[2].content, "untrusted data"));
		CHECK(contains(fallback[2].content, "call-a"));
		CHECK(contains(fallback[2].content, "first file"));
	}
	CHECK(json_tool_conversation({ { "tool", "orphan", {}, "unknown" } }, error).empty());
	CHECK(!error.empty());
	auto rejects = [&](const std::vector<GoKiloMessage> &p_messages) {
		CHECK(build_conversation_request_json(DEFAULT_FREE_MODEL, p_messages, true, tools, error).empty());
		CHECK(!error.empty());
	};
	auto invalid = messages;
	invalid.pop_back();
	rejects(invalid);
	invalid = messages;
	invalid[3].tool_call_id = "call-a";
	rejects(invalid);
	invalid = messages;
	invalid[1].tool_calls[1].id = "call-a";
	rejects(invalid);
	invalid = messages;
	invalid[1].tool_calls[0].arguments = "[]";
	rejects(invalid);
	invalid = messages;
	invalid[2].role = "user";
	rejects(invalid);
	rejects({ { "tool", "orphan", {}, "unknown" } });
	CHECK(build_conversation_request_json(DEFAULT_FREE_MODEL, messages, true, "{}", error).empty());
	// A second round keeps original call IDs and all previous results.
	messages.push_back({ "assistant", "", { { "call-c", "read_file", "{}" } }, "" });
	messages.push_back({ "tool", "third file", {}, "call-c" });
	CHECK(!build_conversation_request_json(DEFAULT_FREE_MODEL, messages, true, tools, error).empty());
	messages.clear();
	for (int i = 0; i < 21; ++i) {
		const std::string id = "round-" + std::to_string(i);
		messages.push_back({ "assistant", "", { { id, "read_file", "{}" } }, "" });
		messages.push_back({ "tool", "result", {}, id });
	}
	rejects(messages);
}

void test_lfs_policy() {
	using namespace go;
	LfsPolicy policy;
	policy.mode = LfsMode::SIZE;
	policy.threshold_mib = 5;
	CHECK(!lfs_policy_selects(policy, "assets/small.png", 5 * 1024 * 1024 - 1));
	CHECK(lfs_policy_selects(policy, "assets/large.data", 5 * 1024 * 1024));
	CHECK(!lfs_policy_selects(policy, "assets/scene.TSCN", 100 * 1024 * 1024));
	policy.mode = LfsMode::FOLDERS;
	policy.folders = { "Art Pack", "audio" };
	CHECK(lfs_policy_selects(policy, "Art Pack/nested/tiny.png", 1));
	CHECK(lfs_policy_selects(policy, "audio/sound.wav", 1));
	CHECK(!lfs_policy_selects(policy, "audio-other/sound.wav", 100 * 1024 * 1024));
	CHECK(!lfs_policy_selects(policy, "outside/big.png", 100 * 1024 * 1024));
	CHECK(!lfs_policy_selects(policy, "Art Pack/scene.gd", 1));
	for (const char *folder : { "../escape", "/absolute", "C:/escape", ".git", "art/.godot", "art/*", "art\nrule", "", "art//bad" }) {
		CHECK(!valid_lfs_folder(folder));
	}
	const auto patterns = lfs_folder_patterns(policy.folders);
	const auto exclusions = lfs_folder_patterns(policy.folders, true);
	const std::string original = "*.custom filter=custom\n";
	const std::string merged = merge_gitattributes(original, patterns, exclusions);
	CHECK_EQ(merged, merge_gitattributes(merged, patterns, exclusions));
	const std::string removed = merge_gitattributes(merged, {});
	CHECK(contains(removed, "*.custom filter=custom"));
	CHECK(!contains(removed, "Art Pack"));
	CHECK_EQ(lfs_literal_pattern("art pack/large.png"), std::string("\"/art pack/large.png\""));
}

void test_lfs_rules() {
	using namespace go;
	CHECK(is_text_format("res://scene.tscn"));
	CHECK(is_text_format("res://script.gd"));
	CHECK(is_text_format("res://model.gltf"));
	CHECK(!is_text_format("res://hero.png"));
	CHECK(is_lfs_pattern("res://hero.png"));
	CHECK(is_lfs_pattern("res://ARCHIVE.ZIP"));
	CHECK(is_lfs_pattern("res://model.tres.bin"));
	CHECK(!is_lfs_pattern("res://scene.tscn"));
	CHECK_EQ(suggested_pattern("res://textures/hero.webp"), std::string("*.webp"));

	const std::string existing = "* text=auto eol=lf\n*.gd text eol=lf\n";
	const std::string merged = merge_gitattributes(existing);
	CHECK(go::contains(merged, "* text=auto eol=lf"));
	CHECK(go::contains(merged, "*.gd text eol=lf"));
	CHECK(go::contains(merged, gitattributes_begin_marker()));
	CHECK(go::contains(merged, gitattributes_end_marker()));
	CHECK(go::contains(merged, "*.png filter=lfs diff=lfs merge=lfs -text"));
	const std::string merged_twice = merge_gitattributes(merged);
	CHECK_EQ(std::count(merged_twice.begin(), merged_twice.end(), '*') > 0, true);
	size_t first = merged_twice.find(gitattributes_begin_marker());
	CHECK(first != std::string::npos);
	CHECK(merged_twice.find(gitattributes_begin_marker(), first + 1) == std::string::npos);

	CHECK_EQ(large_file_action_name(classify_large_file("res://new.unknown", 1024, 5, GitHost::CODEBERG).action), std::string("track-lfs"));
	CHECK_EQ(large_file_action_name(classify_large_file("res://big.unknown", 60 * 1024 * 1024, 5, GitHost::CUSTOM).action), std::string("block"));
	LargeFileDecision github = classify_large_file("res://huge.png", 120 * 1024 * 1024, 5, GitHost::GITHUB);
	CHECK_EQ(large_file_action_name(github.action), std::string("warn-quota")); // covered by *.png
	LargeFileDecision github_uncovered = classify_large_file("res://huge.unknown", 120 * 1024 * 1024, 5, GitHost::GITHUB);
	CHECK(github_uncovered.hard_limit);
	CHECK_EQ(large_file_action_name(github_uncovered.action), std::string("block"));
	CHECK_EQ(large_file_action_name(classify_large_file("res://big.gd", 10 * 1024 * 1024, 5, GitHost::NONE).action), std::string("warn-text"));
	CHECK_EQ(large_file_action_name(classify_large_file("res://small.gd", 1024, 5, GitHost::NONE).action), std::string("none"));
	CHECK(is_lfs_pointer_prefix("version https://git-lfs.github.com/spec/v1\noid sha256:..."));
	CHECK(!is_lfs_pointer_prefix("binary data"));
	CHECK(!quota_warning(GitHost::CODEBERG, 1600ULL * 1024 * 1024).empty());
}

void test_kilo_models() {
	using namespace go;
	const std::string json = R"JSON({
		"data": [
			{"id":"kilo-auto/free","name":"Kilo Auto","isFree":true,"supported_parameters":["tools"]},
			{"id":"zero/model","name":"Zero","pricing":{"prompt":"0","completion":"0.0"},"supported_parameters":["tools"]},
			{"id":"paid/model","name":"Paid","pricing":{"prompt":"0.001","completion":"0.002"}},
			{"id":"flag-free/model","name":"Flag","isFree":true}
		]
	})JSON";
	std::string error;
	const std::vector<GoKiloModel> models = parse_models_response(json, error);
	CHECK(error.empty());
	CHECK_EQ(models.size(), size_t(4));
	const std::vector<GoKiloModel> picker = free_models_for_picker(models);
	CHECK_EQ(picker.size(), size_t(3));
	CHECK_EQ(picker.front().id, std::string(DEFAULT_FREE_MODEL));
	bool found_paid = false;
	bool found_zero = false;
	for (const GoKiloModel &model : picker) {
		found_paid = found_paid || model.id == "paid/model";
		found_zero = found_zero || model.id == "zero/model";
	}
	CHECK(found_zero);
	CHECK(!found_paid);
	CHECK(!parse_http_error(429, { "Retry-After: 17" }, "{\"error\":{\"message\":\"slow down\"}}").message.empty());
	const KiloHttpError rate = parse_http_error(429, { "Retry-After: 17" }, "{\"error\":{\"message\":\"slow down\"}}");
	CHECK(rate.is_rate_limit);
	CHECK_EQ(rate.retry_after_seconds, 17);
	CHECK_EQ(rate.message, std::string("slow down"));
	CHECK_EQ(models_endpoint("https://example.test/api/v1/"), std::string("https://example.test/api/v1/models"));
	std::string invalid_error;
	parse_json("{not json", invalid_error);
	CHECK(!invalid_error.empty());
	parse_json(std::string(100, '[') + "0" + std::string(100, ']'), invalid_error);
	CHECK(!invalid_error.empty());
	const auto invalid_prices = parse_models_response(R"({"data":[{"id":"bad-price","pricing":{"prompt":"","completion":""}}]})", error);
	CHECK_EQ(free_models_for_picker(invalid_prices).size(), size_t(1));

	CHECK(is_free_model_id(DEFAULT_FREE_MODEL));
	CHECK(is_free_model_id("vendor/model:free"));
	CHECK(!is_free_model_id("vendor/paid-model"));
	CHECK(!is_free_model_id("a model with spaces"));

	const std::string request = build_chat_request_json(
			DEFAULT_FREE_MODEL,
			{ { "system", "You are helpful." }, { "user", "List files" } },
			true,
			"[{\"name\":\"list_files\"}]");
	CHECK(contains(request, "\"model\":\"kilo-auto/free\""));
	CHECK(contains(request, "\"tool_choice\":\"auto\""));
	CHECK(contains(request, "List files"));

	const std::string native_chat = R"JSON({"choices":[{"message":{"content":"Working","tool_calls":[{"id":"call-1","function":{"name":"read_file","arguments":"{\"path\":\"res://player.gd\"}"}}]}}]})JSON";
	const GoKiloChatResponse native = parse_chat_response(native_chat, error);
	CHECK(native.error.empty());
	CHECK_EQ(native.content, std::string("Working"));
	const std::vector<GoKiloToolCall> native_calls = parse_tool_calls_json(native.tool_calls_json);
	CHECK_EQ(native_calls.size(), size_t(1));
	CHECK_EQ(native_calls.front().name, std::string("read_file"));
	CHECK(contains(native_calls.front().arguments, "res://player.gd"));

	const std::string fallback_chat = R"JSON({"choices":[{"message":{"content":"```json\n{\"tool\":\"write_file\",\"arguments\":{\"path\":\"res://test.gd\"}}\n```"}}]})JSON";
	const GoKiloChatResponse fallback = parse_chat_response(fallback_chat, error);
	CHECK(fallback.error.empty());
	CHECK(fallback.used_json_fallback);
	const std::vector<GoKiloToolCall> fallback_calls = parse_tool_calls_json(fallback.tool_calls_json);
	CHECK_EQ(fallback_calls.size(), size_t(1));
	CHECK_EQ(fallback_calls.front().name, std::string("write_file"));
	CHECK(contains(fallback_calls.front().arguments, "res://test.gd"));
}

void test_commit_messages() {
	using namespace go;
	CHECK_EQ(fallback_commit_message(), std::string("chore: update project files"));
	CHECK(looks_like_conventional_commit("feat: add player"));
	CHECK(!looks_like_conventional_commit("add player"));
	const std::string raw = "```text\nfeat: add a new player controller\n\n- handles input\n- token=should-not-appear\n```";
	const std::string sanitized = sanitize_commit_message(raw);
	CHECK(starts_with(sanitized, "feat:"));
	CHECK(!contains(sanitized, "```"));
	CHECK(!contains(sanitized, "token="));
	CHECK_EQ(sanitize_commit_message(""), fallback_commit_message());
	CHECK(looks_like_secret_file("res://.env"));
	CHECK(looks_like_secret_file("res://config/api_token.json"));
	CHECK(!looks_like_secret_file("res://scripts/player.gd"));
	const std::string diff = "diff --git a/.env b/.env\n+++ b/.env\n+API_KEY=secret\ndiff --git a/player.gd b/player.gd\n+print('hello')\n";
	const std::string truncated = truncate_diff(diff, 10000, { ".env", "player.gd" });
	CHECK(contains(truncated, "[GO. redacted sensitive file: .env]"));
	CHECK(!contains(truncated, "API_KEY=secret"));
	CHECK(contains(truncated, "print('hello')"));
	CHECK(contains(build_commit_prompt("M player.gd", "1 file changed", diff), "Conventional Commits"));
	CHECK(looks_like_secret_file("config/apiKey.json"));
	for (const std::string &header : std::vector<std::string>{
				 "diff --git a/.env b/normal.txt", "diff --git a/normal.txt b/.env",
				 "diff --git \"a/hidden\\056env\" \"b/hidden\\056env\"",
				 "diff --git a/space name b/space name", "diff --git malformed" }) {
		CHECK(!contains(truncate_diff(header + "\n+PRIVATE_PAYLOAD\n", 12000), "PRIVATE_PAYLOAD"));
	}
	CHECK(!contains(truncate_diff("diff --git a/.env b/.env\n diff --git a/public.gd b/public.gd\n+PRIVATE_PAYLOAD\n", 12000), "PRIVATE_PAYLOAD"));
	CHECK(!contains(truncate_diff("diff --git a/public.gd b/public.gd\n+api_key: \"PRIVATE_PAYLOAD\"\n+CONTINUATION_SECRET\n", 12000), "CONTINUATION_SECRET"));
	CHECK(!contains(truncate_diff("diff --git a/public.gd b/public.gd\n+-----BEGIN PRIVATE KEY-----\n+PRIVATE_PAYLOAD\n", 12000), "PRIVATE_PAYLOAD"));
	CHECK(!contains(truncate_diff("diff --git a/yarn.lock b/yarn.lock\n+LOCK_PAYLOAD\n", 12000), "LOCK_PAYLOAD"));
	CHECK(!contains(truncate_diff("diff --git a/image.png b/image.png\nGIT binary patch\nBINARY_PAYLOAD\n", 12000), "BINARY_PAYLOAD"));
	std::string many_secrets;
	for (int i = 0; i < 1000; ++i) {
		many_secrets += "diff --git a/.env b/.env\n+PRIVATE_PAYLOAD\n";
	}
	for (size_t limit : { size_t(0), size_t(1), size_t(20), size_t(512), size_t(12000) }) {
		CHECK(truncate_diff(many_secrets, limit).size() <= limit);
	}
	const auto bounded_prompt = build_commit_prompt(std::string(100000, 'x'), std::string(100000, 'y'), many_secrets);
	CHECK(bounded_prompt.size() < 18000);
	CHECK(!contains(bounded_prompt, "PRIVATE_PAYLOAD"));
}

void test_auto_commit_state() {
	using namespace go;
	AutoCommitPreflight no_changes;
	no_changes.is_repo = true;
	no_changes.has_changes = false;
	no_changes.user_name_set = true;
	no_changes.user_email_set = true;
	AutoCommitStateMachine no_op(make_auto_commit_plan(true, true, false));
	CHECK(!no_op.begin(no_changes));
	CHECK(!no_op.is_locked());
	CHECK(!no_op.is_active());
	CHECK(no_op.invariant_holds());
	CHECK_EQ(stage_name(no_op.current_stage()), std::string("failed"));

	AutoCommitPreflight good;
	good.is_repo = true;
	good.has_changes = true;
	good.user_name_set = true;
	good.user_email_set = true;
	AutoCommitPlan plan = make_auto_commit_plan(false, false, true);
	bool has_push = false;
	for (AutoCommitStage stage : plan.stages) {
		has_push = has_push || stage == AutoCommitStage::PUSH;
	}
	CHECK(!has_push);
	AutoCommitStateMachine success(plan);
	CHECK(success.begin(good));
	CHECK(success.is_locked());
	CHECK(success.is_active());
	CHECK(success.invariant_holds());
	for (size_t i = 1; i < plan.stages.size(); ++i) {
		CHECK(success.advance());
		CHECK(success.invariant_holds());
	}
	CHECK(success.finish());
	CHECK(!success.is_locked());
	CHECK(success.invariant_holds());
	CHECK_EQ(stage_name(success.current_stage()), std::string("done"));

	AutoCommitStateMachine failure(plan);
	CHECK(failure.begin(good));
	CHECK(failure.advance());
	CHECK(!failure.fail("network error"));
	CHECK(!failure.is_locked());
	CHECK(!failure.is_active());
	CHECK(failure.invariant_holds());
	CHECK_EQ(failure.error(), std::string("network error"));
	CHECK_EQ(stage_name(failure.current_stage()), std::string("failed"));

	AutoCommitPlan push_plan = make_auto_commit_plan(true, false, false);
	CHECK(push_plan.will_push);
	CHECK_EQ(stage_name(push_plan.stages.back()), std::string("push"));
}

void test_system_git() {
	using namespace go;

	// Godot builds with C++ exceptions disabled. Size parsing must be exception-free.
	CHECK_EQ(parse_size_string(""), uint64_t(0));
	CHECK_EQ(parse_size_string("not-a-size"), uint64_t(0));
	CHECK_EQ(parse_size_string("2.0 MB"), uint64_t(2 * 1024 * 1024));

	const GitCommand status_cmd = status("/tmp/project");
	CHECK(status_cmd.valid);
	CHECK_EQ(status_cmd.executable, std::string("git"));
	CHECK_EQ(status_cmd.arguments[0], std::string("-C"));
	CHECK_EQ(status_cmd.arguments[1], std::string("/tmp/project"));
	CHECK_EQ(status_cmd.arguments[2], std::string("status"));
	CHECK(contains(command_display(status_cmd), "status"));

	const GitCommand unsafe_project = status("-unsafe");
	CHECK(!unsafe_project.valid);

	const GitCommand remote_cmd = remote_add("/tmp/project", "origin", "https://codeberg.org/owner/repo.git");
	CHECK(remote_cmd.valid);
	CHECK_EQ(remote_cmd.arguments.back(), std::string("https://codeberg.org/owner/repo.git"));

	const GitCommand bad_remote = remote_add("/tmp/project", "origin", "https://user:secret@example.com/repo.git");
	CHECK(!bad_remote.valid);

	const GitCommand push_cmd = push("/tmp/project", "origin", "main", true);
	CHECK(push_cmd.valid);
	CHECK_EQ(push_cmd.arguments[2], std::string("push"));
	CHECK_EQ(push_cmd.arguments[3], std::string("-u"));
	CHECK_EQ(push_cmd.arguments.back(), std::string("main"));

	const std::string porcelain =
			"## main...origin/main [ahead 1, behind 2]\n"
			"M  file.gd\n"
			"?? new.gd\n"
			"UU conflict.txt\n"
			"R  old.txt -> new.txt\n";
	const GitStatus parsed = parse_status_porcelain(porcelain);
	CHECK_EQ(parsed.branch, std::string("main"));
	CHECK_EQ(parsed.ahead, 1);
	CHECK_EQ(parsed.behind, 2);
	CHECK(parsed.has_changes);
	CHECK(parsed.merge_conflict);
	CHECK_EQ(parsed.entries.size(), size_t(4));

	std::string status_error;
	const std::string nul(1, '\0');
	const GitStatus with_branch = parse_status_porcelain_z("## main...origin/main [ahead 2, behind 3]" + nul + "?? other\nfile.gd" + nul, status_error);
	CHECK(status_error.empty());
	CHECK(with_branch.branch == "main" && with_branch.ahead == 2 && with_branch.behind == 3);
	CHECK(with_branch.entries.size() == 1 && with_branch.entries[0].path == "other\nfile.gd");
	const GitStatus unborn = parse_status_porcelain_z("## No commits yet on main" + nul + "AD removed.txt" + nul, status_error);
	CHECK(status_error.empty());
	CHECK(unborn.branch == "main" && unborn.entries.size() == 1 && unborn.entries[0].path == "removed.txt");
	CHECK(parse_branch_name("## Initial commit on main") == "main");
	const GitStatus clean_branch = parse_status_porcelain_z("## main...origin/main" + nul, status_error);
	CHECK(status_error.empty() && !clean_branch.has_changes && clean_branch.entries.empty());
	const GitStatus nul_status = parse_status_porcelain_z("R  new \"name\".gd" + nul + "old\nname.gd" + nul + "?? other\nfile.gd" + nul, status_error);
	CHECK(status_error.empty());
	CHECK_EQ(nul_status.entries.size(), size_t(2));
	CHECK_EQ(nul_status.entries.front().path, std::string("new \"name\".gd"));
	CHECK_EQ(nul_status.entries.back().path, std::string("other\nfile.gd"));
	CHECK(!parse_status_porcelain_z("M  incomplete", status_error).has_changes);
	CHECK(!status_error.empty());
	CHECK(!parse_status_porcelain_z("R  new" + nul, status_error).has_changes);
	CHECK(!status_error.empty());
	CHECK(!parse_status_porcelain_z("", status_error).has_changes);
	CHECK(status_error.empty());
	CHECK(!is_lfs_pointer_content("version https://git-lfs.github.com/spec/v1\noid sha256:abc\nsize 123\n"));
	CHECK(!is_lfs_pointer_content("version https://git-lfs.github.com/spec/v1\n"));

	int ahead = 0;
	int behind = 0;
	CHECK(parse_ahead_behind("3\t4", ahead, behind));
	CHECK_EQ(ahead, 3);
	CHECK_EQ(behind, 4);

	const std::vector<GitLogEntry> entries = parse_log(
			"abc123\x1f"
			"Author\x1f"
			"2026-10-27\x1f"
			"initial commit\x1e");
	CHECK_EQ(entries.size(), size_t(1));
	CHECK_EQ(entries.front().hash, std::string("abc123"));
	CHECK_EQ(entries.front().subject, std::string("initial commit"));

	const LfsSnapshot snapshot = parse_lfs_ls_files(
			"oid123 * hero.png (2.0 MB)\n"
			"oid456 - music.ogg (512 KB)\n");
	CHECK_EQ(snapshot.files.size(), size_t(2));
	CHECK(snapshot.files[0].materialized);
	CHECK(!snapshot.files[1].materialized);
	CHECK(snapshot.total_bytes >= 2ULL * 1024 * 1024);
	CHECK_EQ(snapshot.largest.size(), size_t(2));

	CHECK(is_lfs_pointer_content("version https://git-lfs.github.com/spec/v1\noid sha256:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\nsize 123\n"));
	CHECK(!is_lfs_pointer_content("not a pointer"));

	const std::vector<std::pair<std::string, uint64_t>> files = {
		{ "res://hero.unknown", 6ULL * 1024 * 1024 },
	};
	const std::vector<std::string> patterns = lfs_patterns_for_files(files, 5, GitHost::CODEBERG);
	CHECK(!patterns.empty());
	CHECK_EQ(patterns.front(), std::string("*.unknown"));

	const GitCommand install_linux = lfs_install_linux();
	CHECK(install_linux.valid);
	CHECK_EQ(install_linux.executable, std::string("pkexec"));
	const GitCommand install_windows = lfs_install_windows();
	CHECK(install_windows.valid);
	CHECK_EQ(install_windows.executable, std::string("winget"));
}

} // namespace

int main() {
	{
		go::ChatHistory history;
		history.append("user", "Unicode: Grüße 🌍, quotes \" and newline\n");
		history.append("tool", "{\"name\":\"delete_file\"} is display text, not an action");
		const std::string saved = history.serialize();
		go::ChatHistory restored;
		std::string error;
		CHECK(restored.load(saved, error));
		CHECK_EQ(restored.serialize(), saved);
		CHECK(!restored.load("{\"version\":2,\"sessions\":[]}", error));
		CHECK_EQ(restored.serialize(), saved); // Invalid files do not destroy existing state.
		CHECK(!restored.load("{\"version\":1,\"sessions\":[[{\"role\":42,\"text\":true}]]}", error));
		CHECK(!restored.load(std::string(go::ChatHistory::MAX_BYTES + 1, 'x'), error));
		for (int session = 0; session < 30; ++session) {
			history.new_session();
			history.append("user", std::to_string(session));
		}
		CHECK_EQ(history.get_sessions().size(), go::ChatHistory::MAX_SESSIONS);
		for (int message = 0; message < 220; ++message) {
			history.append("assistant", "reply");
		}
		CHECK_EQ(history.get_sessions().back().size(), go::ChatHistory::MAX_MESSAGES);
		history.append("assistant", std::string(15999, 'x') + "🌍");
		CHECK_EQ(history.get_sessions().back().back().text.size(), size_t(15999));
		for (int message = 0; message < 50; ++message) {
			history.append("tool", std::string(20000, '\n'));
		}
		CHECK(history.serialize().size() <= go::ChatHistory::MAX_BYTES);
		CHECK(restored.load(history.serialize(), error));
		history.clear();
		CHECK(history.get_sessions().empty());
	}

	test_remote_parser();
	test_path_guardrails();
	test_agentics_tools();
	test_git_reminder_policy();
	test_lfs_rules();
	test_lfs_policy();
	test_native_conversation();
	test_system_git();
	test_kilo_models();
	test_commit_messages();
	test_auto_commit_state();
	if (failures > 0) {
		std::cerr << failures << " guardrail check(s) failed." << std::endl;
		return 1;
	}
	std::cout << "OK: GO. standalone guardrails passed" << std::endl;
	return 0;
}
