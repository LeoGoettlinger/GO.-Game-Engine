/**************************************************************************/
/*  go_agentics_dock_plugin.cpp                                           */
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

#include "go_agentics_dock_plugin.h"

#include "go_agentics_dock.h"
#include "go_suite_icons.h"
#include "go_suite_registry.h"

#include "core/string/ustring.h"
#include "editor/docks/editor_dock.h"
#include "editor/docks/editor_dock_manager.h"
#include "editor/themes/editor_scale.h"

void GoAgenticsDockPlugin::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			if (dock != nullptr) {
				break;
			}
			dock = memnew(EditorDock);
			dock->set_name("GO. Code Agentics");
			dock->set_title(TTR("Code Agentics"));
			dock->set_layout_key("go_code_agentics");
			dock->set_dock_icon(go_suite::agentics_dock_icon());
			dock->set_default_slot(EditorDock::DOCK_SLOT_RIGHT_UR);
			dock->set_custom_minimum_size(Size2(240, 0) * EDSCALE);

			content = memnew(GoAgenticsDock);
			dock->add_child(content);
			EditorDockManager *manager = EditorDockManager::get_singleton();
			if (manager != nullptr) {
				manager->add_dock(dock);
				GoSuiteRegistry::set_agentics_dock(dock);
			} else {
				dock->queue_free();
				dock = nullptr;
				content = nullptr;
			}
		} break;

		case NOTIFICATION_EXIT_TREE: {
			GoSuiteRegistry::set_agentics_dock(nullptr);
			EditorDockManager *manager = EditorDockManager::get_singleton();
			if (dock != nullptr && manager != nullptr) {
				manager->remove_dock(dock);
			}
			if (dock != nullptr) {
				dock->queue_free();
				dock = nullptr;
			}
			content = nullptr;
		} break;
	}
}

GoAgenticsDockPlugin::GoAgenticsDockPlugin() {
}
