/**************************************************************************/
/*  go_git_dock.cpp                                                       */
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

#include "go_git_dock.h"

#include "go_auto_commit_controller.h"
#include "go_commit_message.h"
#include "go_git_lifecycle.h"
#include "go_git_remote.h"
#include "go_lfs_dialog.h"
#include "go_plugins_dialog.h"
#include "go_remote_assistant.h"
#include "go_suite_registry.h"
#include "go_system_git_runner.h"

#include "core/config/project_settings.h"
#include "core/object/callable_mp.h"
#include "core/string/ustring.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/button.h"
#include "scene/gui/dialogs.h"
#include "scene/gui/flow_container.h"
#include "scene/gui/item_list.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/text_edit.h"

void GoGitDock::_append_output(const String &p_text) {
	if (output != nullptr) {
		output->set_text(output->get_text() + p_text + "\n");
	}
}

void GoGitDock::_on_refresh_pressed() {
	refresh_status();
}

void GoGitDock::_set_git_busy(bool p_busy) {
	GoSuiteRegistry::set_git_job_busy(p_busy);
	for (Button *button : { refresh_button, commit_button, pull_button, push_button, fetch_button, remote_button, lfs_button, log_button, auto_commit_button }) {
		if (button != nullptr) {
			button->set_disabled(p_busy);
		}
	}
	commit_input->set_editable(!p_busy);
	cancel_git_button->set_disabled(!p_busy);
	set_process(p_busy);
}

bool GoGitDock::_launch_git(const go::GitCommand &p_command) {
	if (!git_process.start(p_command)) {
		_append_output(TTR("Could not start Git: ") + git_process.get_output());
		git_action = GitAction::NONE;
		git_phase = 0;
		_set_git_busy(false);
		return false;
	}
	return true;
}

void GoGitDock::_start_git(GitAction p_action) {
	if (git_action != GitAction::NONE || git_process.is_running() || (GoSuiteRegistry::is_git_job_busy() || GoSuiteRegistry::is_quit_pending())) {
		return;
	}
	git_action = p_action;
	git_cancelled = false;
	git_branch.clear();
	git_phase = 3;
	_set_git_busy(true);
	_append_output(TTR("Git operation running. Cancel does not undo completed local or remote changes."));
	const std::string &project = controller.get_project_path();
	if (p_action == GitAction::PULL || p_action == GitAction::PUSH) {
		git_phase = 1;
		_launch_git(go::branch_show_current(project));
	} else if (p_action == GitAction::FETCH) {
		_launch_git(go::fetch(project));
	} else if (p_action == GitAction::COMMIT) {
		_launch_git(go::commit(project, go::sanitize_commit_message(go_suite::to_std_string(commit_input->get_text()))));
	}
}

void GoGitDock::_finish_git() {
	const bool success = git_process.succeeded() && !git_cancelled;
	_append_output(success ? TTR("Git operation finished.") : TTR("Git operation did not complete successfully. Inspect repository status before retrying."));
	_append_output(git_process.get_output());
	if (success && git_action == GitAction::COMMIT) {
		commit_input->clear();
	}
	git_action = GitAction::NONE;
	git_phase = 0;
	_set_git_busy(false);
	// Do not immediately issue synchronous status commands after cancellation:
	// credential helpers or remote hooks may still be terminating.
}

void GoGitDock::_poll_git() {
	if (git_action == GitAction::NONE || !git_process.poll()) {
		return;
	}
	const std::string &project = controller.get_project_path();
	if (git_phase == 1 && git_process.succeeded()) {
		git_branch = go::parse_branch_name(go_suite::to_std_string(git_process.get_stdout()));
		if (git_branch.empty()) {
			_append_output(TTR("Detached HEAD: select a branch before pull or push."));
			git_cancelled = true;
			_finish_git();
			return;
		}
		if (git_action == GitAction::PUSH) {
			git_phase = 2;
			_launch_git(go::git(project, { "rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{u}" }));
		} else {
			git_phase = 3;
			_launch_git(go::pull(project, "origin", git_branch));
		}
		return;
	}
	if (git_phase == 2 && !git_process.has_process_error()) {
		const bool upstream = git_process.succeeded();
		git_phase = 3;
		_launch_git(go::push(project, "origin", git_branch, !upstream));
		return;
	}
	_finish_git();
}

void GoGitDock::_on_cancel_git_pressed() {
	if (owns_snapshot_job) {
		snapshot_job.cancel();
		_poll_snapshot();
		return;
	}
	if (git_action == GitAction::NONE) {
		return;
	}
	git_cancelled = true;
	git_process.cancel();
	_finish_git();
}

void GoGitDock::_notification(int p_what) {
	if (p_what == NOTIFICATION_PROCESS) {
		_poll_git();
		_poll_snapshot();
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		if (git_action != GitAction::NONE || owns_snapshot_job) {
			GoSuiteRegistry::set_git_job_busy(false);
		}
		git_process.cancel();
		snapshot_job.cancel();
		owns_snapshot_job = false;
		git_action = GitAction::NONE;
		set_process(false);
	}
}

void GoGitDock::_on_commit_pressed() {
	if (commit_input == nullptr || commit_input->get_text().strip_edges().is_empty()) {
		_append_output(TTR("Enter a commit message first."));
		return;
	}
	_start_git(GitAction::COMMIT);
}

void GoGitDock::_on_fetch_pressed() {
	_start_git(GitAction::FETCH);
}

void GoGitDock::_on_pull_pressed() {
	_start_git(GitAction::PULL);
}

void GoGitDock::_on_push_pressed() {
	_start_git(GitAction::PUSH);
}

void GoGitDock::_on_auto_commit_pressed() {
	if (!GoSuiteRegistry::is_auto_commit_available() || GoSuiteRegistry::is_git_job_busy() || GoSuiteRegistry::is_quit_pending()) {
		return;
	}
	auto_commit_confirmation->popup_centered(Size2i(640, 260));
}

void GoGitDock::_start_auto_commit() {
	if (auto_commit_controller == nullptr || auto_commit_controller->is_running()) {
		return;
	}
	if (auto_commit_button != nullptr) {
		auto_commit_button->set_disabled(true);
	}
	if (!auto_commit_controller->start()) {
		_append_output(TTR("Automatic Commit could not start. Check the Git status and user configuration."));
		refresh_status();
	}
}

void GoGitDock::_on_auto_commit_finished(bool p_success, const String &p_message) {
	refresh_status();
	_append_output((p_success ? TTR("Success: ") : TTR("Error: ")) + p_message);
}

void GoGitDock::_on_remote_pressed() {
	if ((GoSuiteRegistry::is_git_job_busy() || GoSuiteRegistry::is_quit_pending())) {
		return;
	}
	if (remote_dialog != nullptr) {
		remote_dialog->popup_centered();
	}
}

void GoGitDock::_on_lfs_pressed() {
	if ((GoSuiteRegistry::is_git_job_busy() || GoSuiteRegistry::is_quit_pending())) {
		return;
	}
	if (lfs_dialog != nullptr) {
		lfs_dialog->popup_centered();
	}
}

void GoGitDock::_on_log_pressed() {
	if ((GoSuiteRegistry::is_git_job_busy() || GoSuiteRegistry::is_quit_pending())) {
		return;
	}
	std::string error;
	const go_suite::GoGitSnapshot snapshot = controller.snapshot(error);
	if (!snapshot.is_repo) {
		_append_output(TTR("No Git repository in the open project."));
		return;
	}
	for (const go::GitLogEntry &entry : snapshot.recent_log) {
		_append_output(go_suite::to_godot_string(entry.hash.substr(0, 8) + " " + entry.date + " " + entry.subject));
	}
}

void GoGitDock::_on_plugins_pressed() {
	if (plugins_dialog == nullptr) {
		plugins_dialog = memnew(GoPluginsDialog);
		add_child(plugins_dialog);
	}
	plugins_dialog->open();
}

void GoGitDock::set_host_text(const String &p_text) {
	if (host_label != nullptr) {
		host_label->set_text(p_text);
	}
}

void GoGitDock::refresh_status() {
	if (git_action != GitAction::NONE || owns_snapshot_job || GoSuiteRegistry::is_git_job_busy() || GoSuiteRegistry::is_quit_pending()) {
		return;
	}
	snapshot_project = ProjectSettings::get_singleton()->get_resource_path();
	controller.set_project(snapshot_project);
	owns_snapshot_job = true;
	_set_git_busy(true);
	if (!snapshot_job.start(controller.get_project_path())) {
		owns_snapshot_job = false;
		_set_git_busy(false);
		_apply_snapshot(snapshot_job.get_result(), snapshot_job.get_result().error);
		return;
	}
	state_label->set_text(TTR("Reading Git status asynchronously..."));
}

void GoGitDock::_poll_snapshot() {
	if (!owns_snapshot_job || !snapshot_job.poll()) {
		return;
	}
	owns_snapshot_job = false;
	_set_git_busy(false);
	if (snapshot_project != ProjectSettings::get_singleton()->get_resource_path()) {
		_apply_snapshot(go_suite::GoGitSnapshot(), "Project changed while reading Git status");
		return;
	}
	auto snapshot = snapshot_job.get_result();
	if (snapshot.is_repo) {
		controller.decorate_snapshot(snapshot);
	}
	_apply_snapshot(snapshot, snapshot.error);
}

void GoGitDock::_apply_snapshot(const go_suite::GoGitSnapshot &snapshot, const std::string &error) {
	if (output != nullptr) {
		output->set_text("");
	}

	if (!snapshot.is_repo) {
		set_host_text(TTR("Host: Only local"));
		if (state_label != nullptr) {
			state_label->set_text(TTR("No Git repository in the open project."));
		}
		if (changes_list != nullptr) {
			changes_list->clear();
			changes_list->add_item(TTR("Initialize Git or open a project with a repository."));
		}
		for (Button *button : { commit_button, pull_button, push_button, fetch_button, remote_button, lfs_button, log_button, auto_commit_button }) {
			if (button != nullptr) {
				button->set_disabled(true);
			}
		}
		_append_output(TTR("Refresh: ") + go_suite::to_godot_string(error));
		return;
	}

	set_host_text(TTR("Host: ") + go_suite::to_godot_string(go::host_display(snapshot.remote.host_kind)));
	String state = TTR("Branch: ") + go_suite::to_godot_string(snapshot.branch);
	state += TTR("  Ahead/behind: ") + String::num_int64(snapshot.status.ahead) + " / " + String::num_int64(snapshot.status.behind);
	if (snapshot.user_name.empty() || snapshot.user_email.empty()) {
		state += "\n" + TTR("Warning: Git user.name or user.email is not configured.");
	}
	if (snapshot.status.merge_conflict) {
		state += "\n" + TTR("Warning: merge conflicts detected.");
	}
	if (!snapshot.lfs_installed) {
		state += "\n" + TTR("Git LFS is not installed; large assets may be committed as blobs.");
	}
	if (state_label != nullptr) {
		state_label->set_text(state);
	}

	if (changes_list != nullptr) {
		changes_list->clear();
		if (snapshot.status.entries.empty()) {
			changes_list->add_item(TTR("Working tree clean."));
		} else {
			for (const go::GitStatusEntry &entry : snapshot.status.entries) {
				String line = String::chr(entry.index_status) + String::chr(entry.worktree_status) + " " + go_suite::to_godot_string(entry.path);
				if (entry.conflict) {
					line += " " + TTR("(conflict)");
				}
				changes_list->add_item(line);
			}
		}
		for (const std::string &warning : snapshot.large_file_warnings) {
			changes_list->add_item(TTR("Large file: ") + go_suite::to_godot_string(warning));
		}
	}

	for (Button *button : { commit_button, pull_button, push_button, fetch_button, remote_button, lfs_button, log_button, auto_commit_button }) {
		if (button != nullptr) {
			button->set_disabled(false);
		}
	}
	_append_output(TTR("Status refreshed."));
}

void GoGitDock::_bind_methods() {
}

GoGitDock::GoGitDock() {
	add_child(memnew(GoGitLifecycle(callable_mp(this, &GoGitDock::_on_pull_pressed))));
	if (ProjectSettings::get_singleton() != nullptr) {
		controller.set_project(ProjectSettings::get_singleton()->get_resource_path());
	}

	set_custom_minimum_size(Size2(320, 0) * EDSCALE);
	set_v_size_flags(Control::SIZE_EXPAND_FILL);

	remote_dialog = memnew(GoRemoteAssistant(&controller));
	add_child(remote_dialog);
	lfs_dialog = memnew(GoLfsDialog(&controller));
	add_child(lfs_dialog);

	auto_commit_controller = memnew(GoAutoCommitController);
	auto_commit_controller->set_git_controller(&controller);
	auto_commit_controller->connect("finished", callable_mp(this, &GoGitDock::_on_auto_commit_finished));
	add_child(auto_commit_controller);
	// Cross-platform native transaction/lock suites pass; user confirmation remains mandatory.

	Label *title = memnew(Label);
	title->set_text(TTR("GO. Git Suite"));
	title->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	add_child(title);

	host_label = memnew(Label);
	host_label->set_text(TTR("Host: Only local"));
	host_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	host_label->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	add_child(host_label);

	HFlowContainer *toolbar = memnew(HFlowContainer);
	add_child(toolbar);

	refresh_button = memnew(Button);
	refresh_button->set_text(TTR("Refresh"));
	refresh_button->connect("pressed", callable_mp(this, &GoGitDock::_on_refresh_pressed));
	toolbar->add_child(refresh_button);

	commit_button = memnew(Button);
	commit_button->set_text(TTR("Commit"));
	commit_button->set_disabled(true);
	commit_button->connect("pressed", callable_mp(this, &GoGitDock::_on_commit_pressed));
	toolbar->add_child(commit_button);

	pull_button = memnew(Button);
	pull_button->set_text(TTR("Pull"));
	pull_button->set_disabled(true);
	pull_button->connect("pressed", callable_mp(this, &GoGitDock::_on_pull_pressed));
	toolbar->add_child(pull_button);

	push_button = memnew(Button);
	push_button->set_text(TTR("Push"));
	push_button->set_disabled(true);
	push_button->connect("pressed", callable_mp(this, &GoGitDock::_on_push_pressed));
	toolbar->add_child(push_button);

	fetch_button = memnew(Button);
	fetch_button->set_text(TTR("Fetch"));
	fetch_button->set_disabled(true);
	fetch_button->connect("pressed", callable_mp(this, &GoGitDock::_on_fetch_pressed));
	toolbar->add_child(fetch_button);
	cancel_git_button = memnew(Button);
	cancel_git_button->set_text(TTR("Cancel Git"));
	cancel_git_button->set_disabled(true);
	cancel_git_button->connect("pressed", callable_mp(this, &GoGitDock::_on_cancel_git_pressed));
	toolbar->add_child(cancel_git_button);

	HFlowContainer *toolbar_secondary = memnew(HFlowContainer);
	add_child(toolbar_secondary);

	auto_commit_confirmation = memnew(ConfirmationDialog);
	auto_commit_confirmation->set_title(TTR("Confirm Automatic Commit"));
	auto_commit_confirmation->set_autowrap(true);
	auto_commit_confirmation->set_text(TTR("Stage project changes, create a commit and push to origin if configured? A bounded, privacy-filtered diff is sent anonymously to the free Kilo Gateway to generate the message; the gateway may log prompts. Filtering cannot guarantee removal of all secrets. If the gateway fails, a local fallback message is used. Review your changes first. No history is rewritten."));
	auto_commit_confirmation->get_ok_button()->set_text(TTR("Commit and Push"));
	auto_commit_confirmation->connect("confirmed", callable_mp(this, &GoGitDock::_start_auto_commit));
	add_child(auto_commit_confirmation);
	auto_commit_button = memnew(Button);
	auto_commit_button->set_text(TTR("Automatic Commit"));
	auto_commit_button->set_disabled(true);
	auto_commit_button->connect("pressed", callable_mp(this, &GoGitDock::_on_auto_commit_pressed));
	toolbar_secondary->add_child(auto_commit_button);

	remote_button = memnew(Button);
	remote_button->set_text(TTR("Remote Assistant"));
	remote_button->set_disabled(true);
	remote_button->connect("pressed", callable_mp(this, &GoGitDock::_on_remote_pressed));
	toolbar_secondary->add_child(remote_button);

	lfs_button = memnew(Button);
	lfs_button->set_text(TTR("Git LFS"));
	lfs_button->set_disabled(true);
	lfs_button->connect("pressed", callable_mp(this, &GoGitDock::_on_lfs_pressed));
	toolbar_secondary->add_child(lfs_button);

	HFlowContainer *toolbar_tertiary = memnew(HFlowContainer);
	add_child(toolbar_tertiary);

	log_button = memnew(Button);
	log_button->set_text(TTR("Log"));
	log_button->set_disabled(true);
	log_button->connect("pressed", callable_mp(this, &GoGitDock::_on_log_pressed));
	toolbar_tertiary->add_child(log_button);

	plugins_button = memnew(Button);
	plugins_button->set_text(TTR("Bundled Plugins"));
	plugins_button->set_disabled(false);
	plugins_button->connect("pressed", callable_mp(this, &GoGitDock::_on_plugins_pressed));
	toolbar_tertiary->add_child(plugins_button);

	commit_input = memnew(LineEdit);
	commit_input->set_placeholder(TTR("Commit message"));
	add_child(commit_input);

	state_label = memnew(Label);
	state_label->set_text(TTR("Press Refresh to read the Git status."));
	state_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	state_label->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	add_child(state_label);

	changes_list = memnew(ItemList);
	changes_list->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	changes_list->add_item(TTR("No repository status loaded yet."));
	add_child(changes_list);

	output = memnew(TextEdit);
	output->set_editable(false);
	output->set_custom_minimum_size(Size2(0, 120) * EDSCALE);
	output->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	add_child(output);
}
