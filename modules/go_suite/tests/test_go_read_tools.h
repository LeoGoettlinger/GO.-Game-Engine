/**************************************************************************/
/*  test_go_read_tools.h                                                  */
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

#pragma once

// GO. Game Engine — Copyright (c) 2026 SampleCraft / GO. contributors
// SPDX-License-Identifier: MIT

#include "../go_agentics_tool_bridge.h"
#include "../go_plugins_dialog.h"
#include "../go_project_setup.h"
#include "../go_system_git_runner.h"

#include "core/config/project_settings.h"
#include "core/io/config_file.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource.h"
#include "core/io/resource_loader.h"
#include "core/os/os.h"
#include "scene/resources/packed_scene.h"
#include "tests/test_macros.h"
#include "tests/test_utils.h"

namespace TestGoReadTools {
struct Fixture {
	String directory = TestUtils::get_temp_path("go-read-tools-" + itos(OS::get_singleton()->get_ticks_usec()));
	String outside = directory + "-outside.txt";
	String original_project = TestProjectSettingsInternalsAccessor::resource_path();
	Fixture() {
		DirAccess::make_dir_recursive_absolute(directory);
		TestProjectSettingsInternalsAccessor::resource_path() = directory;
	}
	~Fixture() {
		if (FileAccess::exists(outside)) {
			DirAccess::remove_absolute(outside);
		}
		TestProjectSettingsInternalsAccessor::resource_path() = original_project;
		Ref<DirAccess> access = DirAccess::open(directory);
		if (access.is_valid()) {
			access->erase_contents_recursive();
			DirAccess::remove_absolute(directory);
		}
	}
	void write(const String &p_name, const String &p_text) {
		Ref<FileAccess> file = FileAccess::open(directory.path_join(p_name), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string(p_text);
	}
	String call(const std::string &p_name, const std::string &p_args) {
		return GoAgenticsToolBridge().execute({ "read-test", p_name, p_args });
	}
};

TEST_CASE("[GO.][ReadTools] New project without Git Suite never creates Git or enables reminders") {
	Fixture fixture;
	fixture.write("project.godot", "config_version=5\n[application]\nconfig/name=\"GO. Setup Test\"\n");
	String warning;
	REQUIRE(GoProjectSetup::apply(fixture.directory, false, true, warning));
	Ref<ConfigFile> config;
	config.instantiate();
	REQUIRE(config->load(fixture.directory.path_join("project.godot")) == OK);
	CHECK_FALSE(bool(config->get_value("go", "git_suite/enabled")));
	CHECK_FALSE(bool(config->get_value("go", "git_suite/remind_on_open")));
	CHECK_FALSE(bool(config->get_value("go", "git_suite/remind_on_close")));
	CHECK_FALSE(bool(config->get_value("go", "git_suite/lfs/enabled")));
	CHECK_FALSE(DirAccess::dir_exists_absolute(fixture.directory.path_join(".git")));
	CHECK_FALSE(DirAccess::dir_exists_absolute(fixture.directory.path_join("addons")));
}

TEST_CASE("[GO.][ReadTools] New Git Suite project initializes main locally and preserves existing addons") {
	Fixture fixture;
	fixture.write("project.godot", "config_version=5\n[application]\nconfig/name=\"GO. Setup Test\"\n");
	REQUIRE(DirAccess::make_dir_recursive_absolute(fixture.directory.path_join("addons/dialogic")) == OK);
	fixture.write("addons/dialogic/keep.txt", "User content must survive setup\n");
	String warning;
	REQUIRE(GoProjectSetup::apply(fixture.directory, true, false, warning));
	Ref<ConfigFile> config;
	config.instantiate();
	REQUIRE(config->load(fixture.directory.path_join("project.godot")) == OK);
	CHECK(bool(config->get_value("go", "git_suite/enabled")));
	CHECK(bool(config->get_value("go", "git_suite/remind_on_open")));
	CHECK(bool(config->get_value("go", "git_suite/remind_on_close")));
	CHECK_FALSE(bool(config->get_value("go", "git_suite/lfs/enabled")));
	CHECK(FileAccess::get_file_as_string(fixture.directory.path_join("addons/dialogic/keep.txt")) == "User content must survive setup\n");
	CHECK_FALSE(FileAccess::exists(fixture.directory.path_join("addons/dialogic/plugin.cfg")));
	CHECK(FileAccess::get_file_as_string(fixture.directory.path_join(".git/HEAD")).strip_edges() == "ref: refs/heads/main");
}

TEST_CASE("[GO.][ReadTools] New Git Suite project enables only the cold-start verified core defaults") {
	Fixture fixture;
	fixture.write("project.godot", "config_version=5\n[application]\nconfig/name=\"GO. Core Defaults Test\"\n");
	String warning;
	REQUIRE(GoProjectSetup::apply(fixture.directory, true, false, warning));
	Ref<ConfigFile> config;
	config.instantiate();
	REQUIRE(config->load(fixture.directory.path_join("project.godot")) == OK);
	PackedStringArray enabled = config->get_value("editor_plugins", "enabled", PackedStringArray());
	REQUIRE(enabled.size() == 3);
	for (const String &addon : { String("dialogic"), String("phantom_camera"), String("godot_state_charts") }) {
		CHECK(enabled.has("res://addons/" + addon + "/plugin.cfg"));
		CHECK(FileAccess::exists(fixture.directory.path_join("addons").path_join(addon).path_join("plugin.cfg")));
	}
	CHECK(String(config->get_value("autoload", "Dialogic", String())) == "*res://addons/dialogic/Core/DialogicGameHandler.gd");
	CHECK_FALSE(enabled.has("res://addons/dialogue_manager/plugin.cfg"));
	CHECK(String(config->get_value("application", "boot_splash/image", String())) == "res://splash.png");
	// Re-running setup cannot re-enable a plugin the user has disabled.
	config->set_value("editor_plugins", "enabled", PackedStringArray());
	REQUIRE(config->save(fixture.directory.path_join("project.godot")) == OK);
	REQUIRE(GoProjectSetup::apply(fixture.directory, true, false, warning));
	REQUIRE(config->load(fixture.directory.path_join("project.godot")) == OK);
	enabled = config->get_value("editor_plugins", "enabled", PackedStringArray());
	CHECK(enabled.is_empty());
}

TEST_CASE("[GO.][ReadTools] Offline plugin copy rejects missing trees and linked paths") {
	Fixture fixture;
	CHECK(GoPluginsDialog::is_safe_tree(fixture.directory));
	CHECK_FALSE(GoPluginsDialog::is_safe_tree(fixture.directory.path_join("missing")));
	fixture.write("plugin.cfg", "[plugin]\nname=\"Test\"\n");
	CHECK(GoPluginsDialog::is_safe_tree(fixture.directory));
	Ref<DirAccess> access = DirAccess::open(fixture.directory);
	if (access->create_link(fixture.directory.path_join("plugin.cfg"), fixture.directory.path_join("linked.cfg")) == OK) {
		CHECK_FALSE(GoPluginsDialog::is_safe_tree(fixture.directory));
		DirAccess::remove_absolute(fixture.directory.path_join("linked.cfg"));
	}
}

TEST_CASE("[GO.][ReadTools] Bounded reads and search return only approved project text") {
	Fixture fixture;
	fixture.write("player.gd", "extends Node\nvar speed = 100\n# movement\n");
	const String read = fixture.call("read_file", R"({"path":"res://player.gd","start_line":2,"line_limit":1})");
	CHECK(read.contains("\"ok\":true"));
	CHECK(read.contains("var speed = 100"));
	CHECK_FALSE(read.contains("extends Node"));
	CHECK_FALSE(read.contains("movement"));
	const String search = fixture.call("search_text", R"({"query":"speed"})");
	CHECK(search.contains("player.gd:2:"));
	CHECK(fixture.call("list_files", "{}").contains("player.gd"));
	CHECK(fixture.call("read_file", R"({"path":"res://player.gd","line_limit":401})").contains("\"ok\":false"));
	CHECK(fixture.call("read_file", R"({"path":"res://player.gd","start_line":0})").contains("\"ok\":false"));
}

TEST_CASE("[GO.][ReadTools] Sensitive binary oversized and foreign paths are refused") {
	Fixture fixture;
	fixture.write("ordinary.gd", "var api_key = \"fixture_only\"\n");
	fixture.write("secret.txt", "fixture confidential material");
	fixture.write("large.txt", String("x").repeat(200001));
	fixture.write("image.png", "not a supported text extension");
	for (const char *path : { "res://ordinary.gd", "res://secret.txt", "res://large.txt", "res://image.png", "res://../outside.txt", "res://.GIT/config", "res://NUL.txt", "/etc/passwd" }) {
		const String result = fixture.call("read_file", "{\"path\":" + go::escape_json_string(path) + "}");
		CHECK(result.contains("\"ok\":false"));
		CHECK_FALSE(result.contains("fixture_only"));
		CHECK_FALSE(result.contains("confidential material"));
	}
	CHECK_FALSE(fixture.call("search_text", R"({"query":"fixture"})").contains("fixture_only"));
	CHECK_FALSE(fixture.call("list_files", "{}").contains("secret.txt"));
	{
		Ref<FileAccess> file = FileAccess::open(fixture.directory.path_join("binary.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_8(0);
	}
	CHECK(fixture.call("read_file", R"({"path":"res://binary.txt"})").contains("\"ok\":false"));
}
#ifndef WINDOWS_ENABLED
TEST_CASE("[GO.][ReadTools] Symlinks cannot read outside the project or enter listings") {
	Fixture fixture;
	{
		Ref<FileAccess> file = FileAccess::open(fixture.outside, FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("outside fixture sentinel");
	}
	Ref<DirAccess> access = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	REQUIRE(access->create_link(fixture.outside, fixture.directory.path_join("link.txt")) == OK);
	const String result = fixture.call("read_file", R"({"path":"res://link.txt"})");
	CHECK(result.contains("\"ok\":false"));
	CHECK_FALSE(result.contains("outside fixture sentinel"));
	CHECK_FALSE(fixture.call("list_files", "{}").contains("link.txt"));
}
#endif

} // namespace TestGoReadTools

namespace TestGoFileChanges {
TEST_CASE("[GO.][ReadTools] Prepared file changes reject stale approvals and preserve originals") {
	TestGoReadTools::Fixture fixture;
	fixture.write("notes.txt", "original text");
	GoAgenticsToolBridge bridge;
	go::GoKiloToolCall call = { "file-test", "write_file", R"({"path":"res://notes.txt","content":"replacement text"})" };
	String preview;
	String fingerprint;
	REQUIRE(bridge.prepare_file_change(call, preview, fingerprint).is_empty());
	CHECK(preview.contains("original text"));
	CHECK(preview.contains("replacement text"));
	CHECK(bridge.execute(call).contains("\"ok\":false"));
	fixture.write("notes.txt", "external change");
	CHECK(bridge.execute_file_change(call, fingerprint).contains("\"ok\":false"));
	CHECK(FileAccess::get_file_as_string("res://notes.txt") == "external change");
	REQUIRE(bridge.prepare_file_change(call, preview, fingerprint).is_empty());
	CHECK(bridge.execute_file_change(call, fingerprint).contains("\"ok\":true"));
	CHECK(FileAccess::get_file_as_string("res://notes.txt") == "replacement text");
	Ref<DirAccess> backups = DirAccess::open("res://.godot/go_agent_backups");
	REQUIRE(backups.is_valid());
	REQUIRE(backups->list_dir_begin() == OK);
	bool recovered = false;
	for (String name = backups->get_next(); !name.is_empty(); name = backups->get_next()) {
		if (!backups->current_is_dir()) {
			recovered |= FileAccess::get_file_as_string("res://.godot/go_agent_backups/" + name) == "external change";
		}
	}
	backups->list_dir_end();
	CHECK(recovered);
}

TEST_CASE("[GO.][ReadTools] File plans deny ambiguous edits protected files and editor scripts") {
	TestGoReadTools::Fixture fixture;
	fixture.write("notes.txt", "aaa");
	GoAgenticsToolBridge bridge;
	String preview;
	String fingerprint;
	for (const auto &call : {
				 go::GoKiloToolCall{ "test", "edit_file", R"({"path":"res://notes.txt","old_text":"aa","new_text":"b"})" },
				 go::GoKiloToolCall{ "test", "write_file", R"({"path":"res://project.godot","content":"bad"})" },
				 go::GoKiloToolCall{ "test", "write_file", R"({"path":"res://addons/plugin.gd","content":"extends Node"})" },
				 go::GoKiloToolCall{ "test", "create_script", R"({"path":"res://tool.gd","content":"@tool\nextends Node"})" },
				 go::GoKiloToolCall{ "test", "create_script", R"({"path":"res://tool.gd","content":"extends EditorPlugin"})" } }) {
		CHECK_FALSE(bridge.prepare_file_change(call, preview, fingerprint).is_empty());
		CHECK(fingerprint.is_empty());
	}
	CHECK(FileAccess::get_file_as_string("res://notes.txt") == "aaa");
	go::GoKiloToolCall create = { "test", "create_script", R"({"path":"res://player.gd","content":"extends Node\nvar speed = 100\n"})" };
	REQUIRE(bridge.prepare_file_change(create, preview, fingerprint).is_empty());
	CHECK(bridge.execute_file_change(create, fingerprint).contains("\"ok\":true"));
	CHECK(FileAccess::get_file_as_string("res://player.gd").contains("var speed = 100"));
}
} // namespace TestGoFileChanges

namespace TestGoFileChanges {
TEST_CASE("[GO.][ReadTools] Approvals are bound to the project and reject newly loaded resources") {
	TestGoReadTools::Fixture fixture;
	fixture.write("notes.txt", "original");
	GoAgenticsToolBridge bridge;
	go::GoKiloToolCall call = { "test", "write_file", R"({"path":"res://notes.txt","content":"replacement"})" };
	String preview;
	String fingerprint;
	REQUIRE(bridge.prepare_file_change(call, preview, fingerprint).is_empty());
	{
		TestGoReadTools::Fixture other_project;
		other_project.write("notes.txt", "original");
		CHECK(bridge.execute_file_change(call, fingerprint).contains("\"ok\":false"));
		CHECK(FileAccess::get_file_as_string("res://notes.txt") == "original");
	}
	{
		Ref<Resource> resource;
		resource.instantiate();
		resource->set_path("res://notes.txt");
		CHECK(bridge.execute_file_change(call, fingerprint).contains("\"ok\":false"));
		CHECK(FileAccess::get_file_as_string("res://notes.txt") == "original");
	}
	CHECK(bridge.execute_file_change(call, fingerprint).contains("\"ok\":true"));
}
} // namespace TestGoFileChanges

namespace TestGoScriptValidation {
TEST_CASE("[GO.][ReadTools] Script validation parses saved source without loading or initializing scripts") {
	TestGoReadTools::Fixture fixture;
	fixture.write("valid.gd", "extends Node\nvar speed = 100\n");
	const String valid = fixture.call("validate_script", R"({"path":"res://valid.gd"})");
	CHECK(valid.contains("\"ok\":true"));
	CHECK(valid.contains("syntax parsing only"));
	fixture.write("invalid.gd", "extends Node\nfunc broken(\n");
	const String invalid = fixture.call("validate_script", R"({"path":"res://invalid.gd"})");
	CHECK(invalid.contains("\"ok\":false"));
	CHECK(invalid.contains("syntax errors"));
	fixture.write("initialize.gd", "@tool\nextends Node\nstatic func _static_init():\n\tvar file = FileAccess.open(\"res://executed.txt\", FileAccess.WRITE)\n\tfile.store_string(\"executed\")\n");
	CHECK(fixture.call("validate_script", R"({"path":"res://initialize.gd"})").contains("\"ok\":true"));
	CHECK_FALSE(FileAccess::exists("res://executed.txt"));
	CHECK_FALSE(ResourceCache::has("res://initialize.gd"));
	fixture.write("semantic.gd", "extends Node\nfunc example():\n\tunknown_identifier()\n");
	CHECK(fixture.call("validate_script", R"({"path":"res://semantic.gd"})").contains("syntax parsing only"));
	fixture.write("notes.txt", "extends Node");
	CHECK(fixture.call("validate_script", R"({"path":"res://notes.txt"})").contains("\"ok\":false"));
	CHECK(fixture.call("validate_script", R"({"path":"res://.git/config"})").contains("\"ok\":false"));
}

TEST_CASE("[GO.][ReadTools] Project setting reads are allowlisted and never stringify arbitrary variants") {
	TestGoReadTools::Fixture fixture;
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const String name = "application/config/name";
	const bool existed = settings->has_setting(name);
	const Variant previous = settings->get_setting(name, Variant());
	settings->set_setting(name, "GO fixture");
	CHECK(fixture.call("get_project_setting", R"({"name":"application/config/name"})").contains("GO fixture"));
	CHECK(fixture.call("get_project_setting", R"({"name":"private/api_key"})").contains("\"ok\":false"));
	settings->set_setting(name, 123);
	CHECK(fixture.call("get_project_setting", R"({"name":"application/config/name"})").contains("\"ok\":false"));
	settings->set_setting(name, existed ? previous : Variant());
}
} // namespace TestGoScriptValidation

namespace TestGoSceneResourceCreation {
TEST_CASE("[GO.][ReadTools][SceneTree] New scenes and resources require approval and preserve existing files") {
	TestGoReadTools::Fixture fixture;
	GoAgenticsToolBridge bridge;
	String preview;
	String fingerprint;
	go::GoKiloToolCall scene = { "test", "create_scene", R"({"path":"res://player.tscn","type":"CharacterBody2D","name":"Player"})" };
	CHECK(bridge.execute(scene).contains("\"ok\":false"));
	REQUIRE(bridge.prepare_file_change(scene, preview, fingerprint).is_empty());
	CHECK(preview.contains("CharacterBody2D"));
	CHECK_FALSE(FileAccess::exists("res://player.tscn"));
	CHECK(bridge.execute_file_change(scene, fingerprint).contains("\"ok\":true"));
	const String content = FileAccess::get_file_as_string("res://player.tscn");
	CHECK_FALSE(bridge.prepare_file_change(scene, preview, fingerprint).is_empty());
	CHECK(FileAccess::get_file_as_string("res://player.tscn") == content);
	Ref<PackedScene> loaded_scene = ResourceLoader::load("res://player.tscn");
	REQUIRE(loaded_scene.is_valid());
	Node *root = loaded_scene->instantiate();
	REQUIRE(root != nullptr);
	CHECK(root->is_class("CharacterBody2D"));
	CHECK(root->get_name() == StringName("Player"));
	memdelete(root);
	go::GoKiloToolCall texture = { "test", "create_resource", R"({"path":"res://texture.tres","type":"GradientTexture2D"})" };
	CHECK(bridge.prepare_file_change(texture, preview, fingerprint).is_empty());
	CHECK(preview.contains("SubResource"));
	CHECK(preview.contains("width = 32"));
	go::GoKiloToolCall resource = { "test", "create_resource", R"({"path":"res://shape.tres","type":"RectangleShape2D"})" };
	REQUIRE(bridge.prepare_file_change(resource, preview, fingerprint).is_empty());
	CHECK(bridge.execute_file_change(resource, fingerprint).contains("\"ok\":true"));
	Ref<Resource> loaded_resource = ResourceLoader::load("res://shape.tres");
	REQUIRE(loaded_resource.is_valid());
	CHECK(loaded_resource->is_class("RectangleShape2D"));
	for (const auto &call : {
				 go::GoKiloToolCall{ "test", "create_scene", R"({"path":"res://other.tscn","type":"EditorPlugin","name":"Bad"})" },
				 go::GoKiloToolCall{ "test", "create_scene", R"({"path":"res://other.tscn","type":"Node","name":"Bad/Name"})" },
				 go::GoKiloToolCall{ "test", "create_resource", R"({"path":"res://other.tres","type":"GDScript"})" },
				 go::GoKiloToolCall{ "test", "create_resource", R"({"path":"res://other.txt","type":"Gradient"})" } }) {
		CHECK_FALSE(bridge.prepare_file_change(call, preview, fingerprint).is_empty());
		CHECK(fingerprint.is_empty());
	}
}
} // namespace TestGoSceneResourceCreation

namespace TestGoEditorActions {
TEST_CASE("[GO.][ReadTools] Editor execution cannot bypass approval or dereference a missing editor") {
	TestGoReadTools::Fixture fixture;
	GoAgenticsToolBridge bridge;
	for (const auto &call : {
				 go::GoKiloToolCall{ "test", "open_scene", R"({"path":"res://player.tscn"})" },
				 go::GoKiloToolCall{ "test", "run_project", "{}" },
				 go::GoKiloToolCall{ "test", "run_current_scene", "{}" },
				 go::GoKiloToolCall{ "test", "stop_project", "{}" },
				 go::GoKiloToolCall{ "test", "auto_commit", "{}" },
				 go::GoKiloToolCall{ "test", "get_editor_log", "{}" },
				 go::GoKiloToolCall{ "test", "scan_filesystem", "{}" },
				 go::GoKiloToolCall{ "test", "select_node", R"({"node_path":"."})" },
				 go::GoKiloToolCall{ "test", "get_scene_tree", R"({"path":"res://player.tscn"})" },
				 go::GoKiloToolCall{ "test", "save_current_scene", "{}" },
				 go::GoKiloToolCall{ "test", "instantiate_scene", R"({"path":"res://player.tscn","node_path":".","name":"Player"})" },
				 go::GoKiloToolCall{ "test", "attach_script", R"({"script_path":"res://player.gd","node_path":"."})" },
				 go::GoKiloToolCall{ "test", "assign_resource", R"({"path":"res://shape.tres","node_path":"Shape","property":"shape"})" },
				 go::GoKiloToolCall{ "test", "save_scene_as", R"({"path":"res://copy.tscn"})" } }) {
		CHECK(bridge.execute(call).contains("prepared approval snapshot"));
		CHECK(bridge.execute_editor_action(call, "").contains("\"ok\":false"));
		String preview = "stale preview";
		String fingerprint = "stale token";
		CHECK_FALSE(bridge.prepare_editor_action(call, preview, fingerprint).is_empty());
		CHECK(preview.is_empty());
		CHECK(fingerprint.is_empty());
	}
	String preview;
	String fingerprint;
	CHECK_FALSE(bridge.prepare_editor_action({ "test", "read_file", R"({"path":"res://player.gd"})" }, preview, fingerprint).is_empty());
	CHECK_FALSE(bridge.prepare_editor_action({ "test", "open_scene", R"({"path":"res://../outside.tscn"})" }, preview, fingerprint).is_empty());
}
} // namespace TestGoEditorActions

namespace TestGoMainScene {
TEST_CASE("[GO.][ReadTools] Main scene settings require a preview and reject a stale scene file") {
	TestGoReadTools::Fixture fixture;
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const String key = "application/run/main_scene";
	const bool existed = settings->has_setting(key);
	const Variant previous = settings->get_setting(key, Variant());
	struct Restore {
		String key;
		Variant value;
		Variant features;
		~Restore() {
			ProjectSettings::get_singleton()->set_setting(key, value);
			ProjectSettings::get_singleton()->set_setting("application/config/features", features);
		}
	} restore{ key, existed ? previous : Variant(), settings->get_setting("application/config/features") };
	settings->set_setting(key, "res://old.tscn");
	fixture.write("project.godot", "config_version=5\n\n[application]\nrun/main_scene=\"res://old.tscn\"\n");
	fixture.write("player.tscn", "[gd_scene format=3]\n[node name=\"Player\" type=\"Node2D\"]\n");
	GoAgenticsToolBridge bridge;
	go::GoKiloToolCall call = { "test", "set_main_scene", R"({"path":"res://player.tscn"})" };
	String preview;
	String fingerprint;
	CHECK(bridge.execute(call).contains("\"ok\":false"));
	REQUIRE(bridge.prepare_file_change(call, preview, fingerprint).is_empty());
	CHECK(preview.contains("res://old.tscn"));
	CHECK(preview.contains("res://player.tscn"));
	CHECK(String(settings->get_setting(key)) == "res://old.tscn");
	CHECK(settings->get_setting("application/config/features") == restore.features);
	CHECK(FileAccess::get_file_as_string("res://project.godot").contains("res://old.tscn"));
	fixture.write("player.tscn", "[gd_scene format=3]\n[node name=\"Changed\" type=\"Node2D\"]\n");
	CHECK(bridge.execute_file_change(call, fingerprint).contains("\"ok\":false"));
	CHECK(String(settings->get_setting(key)) == "res://old.tscn");
	REQUIRE(bridge.prepare_file_change(call, preview, fingerprint).is_empty());
	CHECK(bridge.execute_file_change(call, fingerprint).contains("\"ok\":true"));
	CHECK(String(settings->get_setting(key)) == "res://player.tscn");
	CHECK(FileAccess::get_file_as_string("res://project.godot").contains("res://player.tscn"));
	CHECK(DirAccess::dir_exists_absolute("res://.godot/go_agent_backups"));
	CHECK_FALSE(bridge.prepare_file_change({ "test", "set_main_scene", R"({"path":"res://missing.tscn"})" }, preview, fingerprint).is_empty());
	CHECK(bridge.prepare_file_change({ "test", "set_project_setting", R"({"name":"application/run/main_scene","value":"res://player.tscn"})" }, preview, fingerprint).is_empty());
	CHECK_FALSE(bridge.prepare_file_change({ "test", "set_project_setting", R"({"name":"application/config/name","value":"unexpected"})" }, preview, fingerprint).is_empty());
}
} // namespace TestGoMainScene
