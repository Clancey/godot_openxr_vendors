/**************************************************************************/
/*  openxr_pico_spatial_anchor_extension.h                               */
/**************************************************************************/
/*                       This file is part of:                            */
/*                              GODOT XR                                  */
/*                      https://godotengine.org                           */
/**************************************************************************/
/* Copyright (c) 2022-present Godot XR contributors (see CONTRIBUTORS.md) */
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

#include <openxr/openxr.h>

#include <godot_cpp/classes/open_xr_extension_wrapper.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/templates/local_vector.hpp>

#include "util.h"

using namespace godot;

// XR_BD_spatial_anchor spec version 2 swapped the uuid and anchor members of
// XrSpatialAnchorCreateCompletionBD. The bundled OpenXR headers (1.1.49) still have
// the version 1 order, but PICO OS 6 runtimes write the version 2 layout.
struct XrSpatialAnchorCreateCompletionBDv2 {
	XrStructureType type;
	void *next;
	XrResult futureResult;
	XrUuidEXT uuid;
	XrAnchorBD anchor;
};
static_assert(sizeof(XrSpatialAnchorCreateCompletionBDv2) == sizeof(XrSpatialAnchorCreateCompletionBD));

// Wraps XR_BD_spatial_sensing, XR_BD_spatial_anchor and XR_BD_spatial_anchor_sharing
// (PICO OS 6). The asynchronous calls use XR_EXT_future, which Godot core requests,
// so this extension only loads its functions.
class OpenXRPicoSpatialAnchorExtension : public OpenXRExtensionWrapper {
	GDCLASS(OpenXRPicoSpatialAnchorExtension, OpenXRExtensionWrapper);

public:
	Dictionary _get_requested_extensions(uint64_t p_xr_version) override;
	uint64_t _set_system_properties_and_get_next_pointer(void *p_next_pointer) override;
	void _on_instance_created(uint64_t p_instance) override;
	void _on_instance_destroyed() override;
	void _on_session_created(uint64_t p_session) override;
	void _on_session_destroyed() override;
	void _on_process() override;
	bool _on_event_polled(const void *p_event) override;

	bool is_anchor_supported() const;
	bool is_sharing_supported() const;
	bool is_ready() const;
	bool start_provider();

	int64_t create_anchor(const Transform3D &p_pose);
	int64_t persist_anchor(int64_t p_anchor_id);
	int64_t unpersist_anchor(int64_t p_anchor_id);
	int64_t share_anchor(int64_t p_anchor_id);
	int64_t load_anchor(const String &p_uuid);
	int64_t load_shared_anchor(const String &p_uuid);
	Variant locate_anchor(int64_t p_anchor_id);
	String get_anchor_uuid(int64_t p_anchor_id) const;
	bool release_anchor(int64_t p_anchor_id);

	int64_t get_last_result_code() const;
	String get_last_result_string();

	static OpenXRPicoSpatialAnchorExtension *get_singleton();

	OpenXRPicoSpatialAnchorExtension();
	~OpenXRPicoSpatialAnchorExtension();

protected:
	static void _bind_methods();

private:
	enum Operation {
		OPERATION_CREATE,
		OPERATION_PERSIST,
		OPERATION_UNPERSIST,
		OPERATION_SHARE,
		OPERATION_DOWNLOAD,
		OPERATION_QUERY,
	};

	struct Request {
		Operation operation = OPERATION_CREATE;
		XrFutureEXT future = XR_NULL_FUTURE_EXT;
		int64_t id = 0;
		int64_t anchor_id = 0;
		XrUuidEXT uuid = {};
	};

	struct Completion {
		int64_t id = 0;
		XrResult result = XR_SUCCESS;
		int64_t anchor_id = 0;
		String uuid;
	};

	struct Anchor {
		XrAnchorBD anchor = XR_NULL_HANDLE;
		XrSpace space = XR_NULL_HANDLE;
		XrUuidEXT uuid = {};
	};

	bool _load_anchor_functions();
	bool _load_sharing_functions();
	XrResult _check_ready(bool p_sharing) const;
	bool _is_anchor_busy(int64_t p_anchor_id) const;
	int64_t _reject(XrResult p_result);
	int64_t _track(Operation p_operation, XrFutureEXT p_future, int64_t p_anchor_id, const XrUuidEXT &p_uuid);
	int64_t _submit_anchor_operation(Operation p_operation, int64_t p_anchor_id);
	XrResult _start_uuid_query(const XrUuidEXT &p_uuid, XrFutureEXT *r_future);
	bool _finish_request(Request &p_request, Completion &r_completion);
	XrResult _resolve_snapshot(XrSenseDataSnapshotBD p_snapshot, const XrUuidEXT &p_uuid, int64_t &r_anchor_id);
	XrResult _register_anchor(XrAnchorBD p_anchor, const XrUuidEXT &p_uuid, int64_t &r_anchor_id);
	XrResult _poll_future(XrFutureEXT p_future, bool &r_ready) const;
	void _poll_start_future();
	void _cancel_future(XrFutureEXT p_future);
	void _destroy_session_objects();
	void cleanup();

	static bool _parse_uuid(const String &p_uuid, XrUuidEXT &r_uuid);
	static String _uuid_to_string(const XrUuidEXT &p_uuid);

	EXT_PROTO_XRRESULT_FUNC3(xrCreateSenseDataProviderBD, (XrSession), session, (const XrSenseDataProviderCreateInfoBD *), createInfo, (XrSenseDataProviderBD *), provider);
	EXT_PROTO_XRRESULT_FUNC3(xrStartSenseDataProviderAsyncBD, (XrSenseDataProviderBD), provider, (const XrSenseDataProviderStartInfoBD *), startInfo, (XrFutureEXT *), future);
	EXT_PROTO_XRRESULT_FUNC3(xrStartSenseDataProviderCompleteBD, (XrSession), session, (XrFutureEXT), future, (XrFutureCompletionEXT *), completion);
	EXT_PROTO_XRRESULT_FUNC3(xrQuerySenseDataAsyncBD, (XrSenseDataProviderBD), provider, (const XrSenseDataQueryInfoBD *), queryInfo, (XrFutureEXT *), future);
	EXT_PROTO_XRRESULT_FUNC3(xrQuerySenseDataCompleteBD, (XrSenseDataProviderBD), provider, (XrFutureEXT), future, (XrSenseDataQueryCompletionBD *), completion);
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySenseDataSnapshotBD, (XrSenseDataSnapshotBD), snapshot);
	EXT_PROTO_XRRESULT_FUNC3(xrGetQueriedSenseDataBD, (XrSenseDataSnapshotBD), snapshot, (XrQueriedSenseDataGetInfoBD *), getInfo, (XrQueriedSenseDataBD *), queriedSenseData);
	EXT_PROTO_XRRESULT_FUNC1(xrStopSenseDataProviderBD, (XrSenseDataProviderBD), provider);
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySenseDataProviderBD, (XrSenseDataProviderBD), provider);
	EXT_PROTO_XRRESULT_FUNC3(xrCreateSpatialEntityAnchorBD, (XrSenseDataProviderBD), provider, (const XrSpatialEntityAnchorCreateInfoBD *), createInfo, (XrAnchorBD *), anchor);
	EXT_PROTO_XRRESULT_FUNC1(xrDestroyAnchorBD, (XrAnchorBD), anchor);
	EXT_PROTO_XRRESULT_FUNC3(xrCreateAnchorSpaceBD, (XrSession), session, (const XrAnchorSpaceCreateInfoBD *), createInfo, (XrSpace *), space);

	EXT_PROTO_XRRESULT_FUNC3(xrCreateSpatialAnchorAsyncBD, (XrSenseDataProviderBD), provider, (const XrSpatialAnchorCreateInfoBD *), info, (XrFutureEXT *), future);
	EXT_PROTO_XRRESULT_FUNC3(xrCreateSpatialAnchorCompleteBD, (XrSenseDataProviderBD), provider, (XrFutureEXT), future, (XrSpatialAnchorCreateCompletionBD *), completion);
	EXT_PROTO_XRRESULT_FUNC3(xrPersistSpatialAnchorAsyncBD, (XrSenseDataProviderBD), provider, (const XrSpatialAnchorPersistInfoBD *), info, (XrFutureEXT *), future);
	EXT_PROTO_XRRESULT_FUNC3(xrPersistSpatialAnchorCompleteBD, (XrSenseDataProviderBD), provider, (XrFutureEXT), future, (XrFutureCompletionEXT *), completion);
	EXT_PROTO_XRRESULT_FUNC3(xrUnpersistSpatialAnchorAsyncBD, (XrSenseDataProviderBD), provider, (const XrSpatialAnchorUnpersistInfoBD *), info, (XrFutureEXT *), future);
	EXT_PROTO_XRRESULT_FUNC3(xrUnpersistSpatialAnchorCompleteBD, (XrSenseDataProviderBD), provider, (XrFutureEXT), future, (XrFutureCompletionEXT *), completion);

	EXT_PROTO_XRRESULT_FUNC3(xrShareSpatialAnchorAsyncBD, (XrSenseDataProviderBD), provider, (const XrSpatialAnchorShareInfoBD *), info, (XrFutureEXT *), future);
	EXT_PROTO_XRRESULT_FUNC3(xrShareSpatialAnchorCompleteBD, (XrSenseDataProviderBD), provider, (XrFutureEXT), future, (XrFutureCompletionEXT *), completion);
	EXT_PROTO_XRRESULT_FUNC3(xrDownloadSharedSpatialAnchorAsyncBD, (XrSenseDataProviderBD), provider, (const XrSharedSpatialAnchorDownloadInfoBD *), info, (XrFutureEXT *), future);
	EXT_PROTO_XRRESULT_FUNC3(xrDownloadSharedSpatialAnchorCompleteBD, (XrSenseDataProviderBD), provider, (XrFutureEXT), future, (XrFutureCompletionEXT *), completion);

	EXT_PROTO_XRRESULT_FUNC3(xrPollFutureEXT, (XrInstance), instance, (const XrFuturePollInfoEXT *), pollInfo, (XrFuturePollResultEXT *), pollResult);
	EXT_PROTO_XRRESULT_FUNC2(xrCancelFutureEXT, (XrInstance), instance, (const XrFutureCancelInfoEXT *), cancelInfo);
	EXT_PROTO_XRRESULT_FUNC4(xrLocateSpace, (XrSpace), space, (XrSpace), baseSpace, (XrTime), time, (XrSpaceLocation *), location);
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySpace, (XrSpace), space);

	static OpenXRPicoSpatialAnchorExtension *singleton;

	HashMap<String, bool *> request_extensions;
	bool bd_spatial_sensing_ext = false;
	bool bd_spatial_anchor_ext = false;
	bool bd_spatial_anchor_sharing_ext = false;
	bool anchor_functions_loaded = false;
	bool sharing_functions_loaded = false;
	bool system_supports_anchor = false;
	bool system_supports_sharing = false;

	XrSystemSpatialSensingPropertiesBD sensing_properties = { XR_TYPE_SYSTEM_SPATIAL_SENSING_PROPERTIES_BD, nullptr, XR_FALSE };
	XrSystemSpatialAnchorPropertiesBD anchor_properties = { XR_TYPE_SYSTEM_SPATIAL_ANCHOR_PROPERTIES_BD, nullptr, XR_FALSE };
	XrSystemSpatialAnchorSharingPropertiesBD sharing_properties = { XR_TYPE_SYSTEM_SPATIAL_ANCHOR_SHARING_PROPERTIES_BD, nullptr, XR_FALSE };

	XrInstance instance = XR_NULL_HANDLE;
	XrSession session = XR_NULL_HANDLE;
	XrSenseDataProviderBD provider = XR_NULL_HANDLE;
	XrFutureEXT start_future = XR_NULL_FUTURE_EXT;
	bool provider_running = false;

	LocalVector<Request> requests;
	HashMap<int64_t, Anchor> anchors;
	int64_t next_request_id = 1;
	int64_t next_anchor_id = 1;
	XrResult last_result = XR_SUCCESS;
};
