/**************************************************************************/
/*  test_go_chat_history.h                                                */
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

#include "../go_agentics_dock.h"
#include "../go_lfs_dialog.h"
#include "../go_suite_registry.h"
#include "../go_system_git_runner.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/object/callable_mp.h"
#include "core/object/message_queue.h"
#include "core/os/os.h"
#include "editor/doc/editor_help.h"
#include "scene/gui/check_button.h"
#include "scene/gui/dialogs.h"
#include "scene/gui/flow_container.h"
#include "scene/gui/label.h"
#include "scene/gui/option_button.h"
#include "scene/gui/text_edit.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "tests/test_macros.h"
#include "tests/test_utils.h"

struct GoChatHistoryDockTest {
	String directory = TestUtils::get_temp_path("go-chat-history-" + itos(OS::get_singleton()->get_ticks_usec()));
	String original_project = TestProjectSettingsInternalsAccessor::resource_path();
	GoChatHistoryDockTest() {
		DirAccess::make_dir_recursive_absolute(directory);
		TestProjectSettingsInternalsAccessor::resource_path() = directory;
	}
	~GoChatHistoryDockTest() {
		TestProjectSettingsInternalsAccessor::resource_path() = original_project;
		Ref<DirAccess> access = DirAccess::open(directory);
		if (access.is_valid()) {
			access->erase_contents_recursive();
			DirAccess::remove_absolute(directory);
		}
	}
	void check_responsive_dock() {
		GoAgenticsDock *dock = memnew(GoAgenticsDock);
		int flow_rows = 0;
		int wrapped_labels = 0;
		bool locked_workspace = false;
		for (int i = 0; i < dock->get_child_count(); ++i) {
			Node *child = dock->get_child(i);
			if (Object::cast_to<HFlowContainer>(child)) {
				++flow_rows;
			}
			Label *label = Object::cast_to<Label>(child);
			if (label == nullptr) {
				continue;
			}
			if (label->get_autowrap_mode() == TextServer::AUTOWRAP_WORD_SMART) {
				++wrapped_labels;
			}
			if (label->get_text() == "Workspace: res:// (locked)") {
				locked_workspace = true;
				CHECK(label->get_tooltip_text() == ProjectSettings::get_singleton()->globalize_path("res://"));
				CHECK_FALSE(label->get_text().contains(directory));
			}
		}
		CHECK(dock->model_picker->get_clip_text());
		CHECK_FALSE(dock->model_picker->is_fit_to_longest_item());
		CHECK(dock->scene_tools->get_clip_text());
		CHECK(dock->chat_input->get_line_wrapping_mode() == TextEdit::LINE_WRAPPING_BOUNDARY);
		CHECK(flow_rows == 2);
		CHECK(wrapped_labels >= 3);
		CHECK(locked_workspace);
		memdelete(dock);
	}
	void check_lfs_cancel() {
		go_suite::GoGitController controller;
		controller.set_project(directory);
		GoLfsDialog *dialog = memnew(GoLfsDialog(&controller));
		SceneTree::get_singleton()->get_root()->add_child(dialog);
		CHECK_FALSE(dialog->owns_job); // Constructor must not start a hidden Git query.
		dialog->_start_command(go::git(go_suite::to_std_string(directory), { "hash-object", "--stdin" }));
		CHECK(dialog->owns_job);
		CHECK(GoSuiteRegistry::is_git_job_busy());
		dialog->_cancel_job();
		CHECK_FALSE(dialog->owns_job);
		CHECK_FALSE(dialog->command_process.is_running());
		CHECK_FALSE(GoSuiteRegistry::is_git_job_busy());
		GoSuiteRegistry::set_git_job_busy(true);
		dialog->_cancel_job();
		CHECK(GoSuiteRegistry::is_git_job_busy());
		dialog->_start_command(go::git(go_suite::to_std_string(directory), { "--version" }));
		CHECK_FALSE(dialog->owns_job);
		GoSuiteRegistry::set_git_job_busy(false);
		dialog->show();
		dialog->_start_command(go::git(go_suite::to_std_string(directory), { "hash-object", "--stdin" }));
		REQUIRE(dialog->owns_job);
		dialog->hide();
		CHECK_FALSE(dialog->owns_job);
		CHECK_FALSE(dialog->command_process.is_running());
		CHECK_FALSE(GoSuiteRegistry::is_git_job_busy());
		memdelete(dialog);
	}
	void check_json_fallback() {
		GoAgenticsDock *dock = memnew(GoAgenticsDock);
		SceneTree::get_singleton()->get_root()->add_child(dock);
		const String calls = go_suite::to_godot_string(go::serialise_tool_calls({
				{ "json-fallback-0", "write_file", R"({"path":"res://fallback.txt","content":"proposed"})" },
		}));
		dock->agent_loop_active = true;
		dock->_on_chat_completed("Proposal", calls, true);
		CHECK(dock->pending_calls.empty()); // Chat-only must never gain tool permission.
		dock->project_tools_requested = true;
		dock->native_tools_requested = false;
		dock->agent_loop_active = true;
		dock->_on_chat_completed("Proposal", calls, true);
		REQUIRE(dock->pending_calls.size() == 1);
		const std::string first_id = dock->pending_calls[0].id;
		dock->_advance_tools();
		CHECK(dock->waiting_approval);
		CHECK_FALSE(FileAccess::exists(directory.path_join("fallback.txt")));
		dock->approval->hide();
		dock->_on_tool_rejected();
		CHECK(dock->agent_loop_steps == 1);
		CHECK_FALSE(FileAccess::exists(directory.path_join("fallback.txt")));
		dock->_on_chat_completed("Second proposal", calls, true);
		REQUIRE(dock->pending_calls.size() == 1);
		CHECK(dock->pending_calls[0].id != first_id);
		dock->_on_stop_pressed();
		dock->agent_loop_steps = 20;
		dock->agent_loop_active = true;
		dock->_on_chat_completed("Over budget", calls, true);
		CHECK(dock->pending_calls.empty());
		CHECK_FALSE(FileAccess::exists(directory.path_join("fallback.txt")));
		memdelete(dock);
	}
	void check_async_status() {
		go_suite::GoSystemGitRunner runner;
		std::string output;
		int exit = -1;
		REQUIRE(runner.run(go::git(go_suite::to_std_string(directory), { "init" }), output, exit));
		REQUIRE(exit == 0);
		{
			Ref<FileAccess> file = FileAccess::open(directory.path_join("private-notes.txt"), FileAccess::WRITE);
			REQUIRE(file.is_valid());
			file->store_string("Private fixture contents");
		}
		GoAgenticsDock *dock = memnew(GoAgenticsDock);
		SceneTree::get_singleton()->get_root()->add_child(dock);
		dock->agent_loop_active = true;
		dock->pending_calls = { { "status-test", "git_status", "{}" } };
		dock->next_call = 0;
		dock->_advance_tools();
		CHECK(dock->owns_agent_git_job);
		CHECK(GoSuiteRegistry::is_git_job_busy());
		const uint64_t start = OS::get_singleton()->get_ticks_msec();
		while (dock->owns_agent_git_job && OS::get_singleton()->get_ticks_msec() - start < 10000) {
			dock->_poll_agent_git();
			OS::get_singleton()->delay_usec(1000);
		}
		CHECK_FALSE(dock->owns_agent_git_job);
		CHECK_FALSE(GoSuiteRegistry::is_git_job_busy());
		CHECK(dock->next_call == 1);
		if (!dock->conversation.empty()) {
			CHECK(dock->conversation.back().content.find("Changed paths:") != std::string::npos);
			CHECK(dock->conversation.back().content.find("private-notes") == std::string::npos);
		}
		dock->next_call = 0;
		dock->_advance_tools();
		CHECK(dock->owns_agent_git_job);
		dock->_on_stop_pressed();
		CHECK_FALSE(dock->owns_agent_git_job);
		CHECK_FALSE(GoSuiteRegistry::is_git_job_busy());
		GoSuiteRegistry::set_git_job_busy(true); // A different operation owns the reservation.
		dock->_on_stop_pressed();
		CHECK(GoSuiteRegistry::is_git_job_busy());
		GoSuiteRegistry::set_git_job_busy(false);
		memdelete(dock);
	}
	void check_file_approval() {
		GoAgenticsDock *dock = memnew(GoAgenticsDock);
		SceneTree::get_singleton()->get_root()->add_child(dock);
		dock->auto_approve->set_pressed(true);
		const String path = directory.path_join("notes.txt");
		auto write = [&](const String &text) {
			Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE);
			REQUIRE(file.is_valid());
			file->store_string(text);
		};
		auto prepare = [&]() {
			dock->agent_loop_active = true;
			dock->next_call = 0;
			dock->pending_calls = { { "approval-test", "write_file", R"({"path":"res://notes.txt","content":"replacement"})" } };
			dock->_advance_tools();
			CHECK(dock->waiting_approval);
			CHECK_FALSE(dock->file_fingerprint.is_empty());
			CHECK(dock->file_preview->get_text().contains("replacement"));
			CHECK(dock->approval_summary->get_parent() == dock->file_preview->get_parent());
			CHECK(dock->approval_summary->get_text().contains("NOT editor Undo/Redo"));
		};
		write("original");
		prepare();
		CHECK(FileAccess::get_file_as_string(path) == "original");
		dock->approval->hide();
		dock->_on_tool_rejected();
		CHECK_FALSE(dock->waiting_approval);
		CHECK(dock->file_fingerprint.is_empty());
		CHECK(FileAccess::get_file_as_string(path) == "original");
		prepare();
		write("external change");
		dock->approval->hide();
		dock->_on_tool_confirmed();
		CHECK(FileAccess::get_file_as_string(path) == "external change");
		CHECK(dock->conversation.back().content.find("changed after approval") != std::string::npos);
		prepare();
		dock->approval->hide();
		dock->_on_tool_confirmed();
		CHECK(FileAccess::get_file_as_string(path) == "replacement");
		CHECK(dock->file_preview->get_text().is_empty());
		prepare();
		dock->_on_stop_pressed();
		CHECK_FALSE(dock->waiting_approval);
		CHECK(dock->pending_calls.empty());
		CHECK(dock->file_fingerprint.is_empty());
		CHECK_FALSE(dock->request_active);
		CHECK(FileAccess::get_file_as_string(path) == "replacement");
		memdelete(dock);
	}
	void check_storage() {
		const String path = directory.path_join(".godot/editor/go_chat_history.json");
		GoAgenticsDock *first = memnew(GoAgenticsDock);
		first->_append_message("user", "Persist Unicode Grüße and a literal delete_file request without replay.");
		CHECK(FileAccess::exists(path));
		CHECK(first->history_error.is_empty());
		memdelete(first);
		GoAgenticsDock *second = memnew(GoAgenticsDock);
		CHECK(second->history.serialize().find("Persist Unicode") != std::string::npos);
		CHECK_FALSE(second->request_active);
		CHECK_FALSE(second->agent_loop_active);
		memdelete(second);
		// Simulate interruption after saving the backup but before replacement.
		REQUIRE(DirAccess::rename_absolute(path, path + ".bak") == OK);
		GoAgenticsDock *recovered = memnew(GoAgenticsDock);
		CHECK(recovered->history.serialize().find("Persist Unicode") != std::string::npos);
		CHECK(FileAccess::exists(path));
		recovered->_clear_history();
		CHECK_FALSE(FileAccess::exists(path));
		CHECK_FALSE(FileAccess::exists(path + ".tmp"));
		CHECK_FALSE(FileAccess::exists(path + ".bak"));
		CHECK(recovered->history.get_sessions().empty());
		memdelete(recovered);
		{
			Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE);
			REQUIRE(file.is_valid());
			file->store_string("broken history");
		}
		GoAgenticsDock *invalid = memnew(GoAgenticsDock);
		CHECK_FALSE(invalid->history_writable);
		CHECK(FileAccess::get_file_as_string(path) == "broken history");
		invalid->_clear_history();
		CHECK(invalid->history_writable);
		CHECK_FALSE(FileAccess::exists(path));
		memdelete(invalid);
	}
};

TEST_CASE("[GO.][ChatHistory][Editor] History survives restart, recovers backup and clears without replay") {
	GoChatHistoryDockTest fixture;
	fixture.check_storage();
}

TEST_CASE("[GO.][ChatHistory][Editor] File approval cannot be bypassed by scene auto-approval") {
	GoChatHistoryDockTest fixture;
	fixture.check_file_approval();
}

TEST_CASE("[GO.][ChatHistory][Editor] Agent Git status is nonblocking private and cancels only its own job") {
	GoChatHistoryDockTest fixture;
	fixture.check_async_status();
}

TEST_CASE("[GO.][ChatHistory][Editor] JSON fallback requires opt-in approval and enforces action budget") {
	GoChatHistoryDockTest fixture;
	fixture.check_json_fallback();
}

TEST_CASE("[GO.][ChatHistory][Editor] LFS operations own and release only their own asynchronous reservation") {
	GoChatHistoryDockTest fixture;
	fixture.check_lfs_cancel();
}

TEST_CASE("[GO.][ChatHistory][Editor] Dock rows wrap and long workspace paths stay in a tooltip") {
	GoChatHistoryDockTest fixture;
	fixture.check_responsive_dock();
}

// Reproduce the late static callback without destroying the test editor's docs.
struct GoEditorHelpDocTest {
	static void check_late_callback() {
		EditorHelp::_wait_for_thread();
		DocTools *saved_doc = EditorHelp::doc;
		DocTools *saved_extension_doc = EditorHelp::ext_doc;
		DocTools extension_doc;
		EditorHelp::doc = nullptr; // The state left by cleanup_doc().
		EditorHelp::ext_doc = &extension_doc;
		callable_mp_static(&EditorHelp::_gen_extensions_docs).call_deferred();
		MessageQueue::get_singleton()->flush();
		CHECK(EditorHelp::doc == nullptr); // Must not resurrect docs at shutdown.
		CHECK(EditorHelp::ext_doc == &extension_doc);
		EditorHelp::doc = saved_doc;
		EditorHelp::ext_doc = saved_extension_doc;
	}
};

TEST_CASE("[GO.][ChatHistory][Editor] Deferred extension docs ignore an already cleaned-up owner") {
	GoEditorHelpDocTest::check_late_callback();
}
