/**************************************************************************/
/*  openxr_pico_spatial_anchor_extension.cpp                             */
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

#include "extensions/openxr_pico_spatial_anchor_extension.h"

#include <godot_cpp/classes/open_xrapi_extension.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <cstring>

using namespace godot;

OpenXRPicoSpatialAnchorExtension *OpenXRPicoSpatialAnchorExtension::singleton = nullptr;

OpenXRPicoSpatialAnchorExtension *OpenXRPicoSpatialAnchorExtension::get_singleton() {
	if (singleton == nullptr) {
		singleton = memnew(OpenXRPicoSpatialAnchorExtension());
	}
	return singleton;
}

OpenXRPicoSpatialAnchorExtension::OpenXRPicoSpatialAnchorExtension() :
		OpenXRExtensionWrapper() {
	ERR_FAIL_COND_MSG(singleton != nullptr, "An OpenXRPicoSpatialAnchorExtension singleton already exists.");

	request_extensions[XR_BD_SPATIAL_SENSING_EXTENSION_NAME] = &bd_spatial_sensing_ext;
	request_extensions[XR_BD_SPATIAL_ANCHOR_EXTENSION_NAME] = &bd_spatial_anchor_ext;
	request_extensions[XR_BD_SPATIAL_ANCHOR_SHARING_EXTENSION_NAME] = &bd_spatial_anchor_sharing_ext;
	singleton = this;
}

OpenXRPicoSpatialAnchorExtension::~OpenXRPicoSpatialAnchorExtension() {
	cleanup();
	singleton = nullptr;
}

void OpenXRPicoSpatialAnchorExtension::_bind_methods() {
	ClassDB::bind_method(D_METHOD("is_anchor_supported"), &OpenXRPicoSpatialAnchorExtension::is_anchor_supported);
	ClassDB::bind_method(D_METHOD("is_sharing_supported"), &OpenXRPicoSpatialAnchorExtension::is_sharing_supported);
	ClassDB::bind_method(D_METHOD("is_ready"), &OpenXRPicoSpatialAnchorExtension::is_ready);
	ClassDB::bind_method(D_METHOD("start_provider"), &OpenXRPicoSpatialAnchorExtension::start_provider);
	ClassDB::bind_method(D_METHOD("create_anchor", "pose"), &OpenXRPicoSpatialAnchorExtension::create_anchor);
	ClassDB::bind_method(D_METHOD("persist_anchor", "anchor_id"), &OpenXRPicoSpatialAnchorExtension::persist_anchor);
	ClassDB::bind_method(D_METHOD("unpersist_anchor", "anchor_id"), &OpenXRPicoSpatialAnchorExtension::unpersist_anchor);
	ClassDB::bind_method(D_METHOD("share_anchor", "anchor_id"), &OpenXRPicoSpatialAnchorExtension::share_anchor);
	ClassDB::bind_method(D_METHOD("load_anchor", "uuid"), &OpenXRPicoSpatialAnchorExtension::load_anchor);
	ClassDB::bind_method(D_METHOD("load_shared_anchor", "uuid"), &OpenXRPicoSpatialAnchorExtension::load_shared_anchor);
	ClassDB::bind_method(D_METHOD("locate_anchor", "anchor_id"), &OpenXRPicoSpatialAnchorExtension::locate_anchor);
	ClassDB::bind_method(D_METHOD("get_anchor_uuid", "anchor_id"), &OpenXRPicoSpatialAnchorExtension::get_anchor_uuid);
	ClassDB::bind_method(D_METHOD("release_anchor", "anchor_id"), &OpenXRPicoSpatialAnchorExtension::release_anchor);
	ClassDB::bind_method(D_METHOD("get_last_result_code"), &OpenXRPicoSpatialAnchorExtension::get_last_result_code);
	ClassDB::bind_method(D_METHOD("get_last_result_string"), &OpenXRPicoSpatialAnchorExtension::get_last_result_string);

	ADD_SIGNAL(MethodInfo("provider_ready", PropertyInfo(Variant::INT, "result")));
	ADD_SIGNAL(MethodInfo("request_completed",
			PropertyInfo(Variant::INT, "request_id"),
			PropertyInfo(Variant::INT, "result"),
			PropertyInfo(Variant::INT, "anchor_id"),
			PropertyInfo(Variant::STRING, "uuid")));
}

Dictionary OpenXRPicoSpatialAnchorExtension::_get_requested_extensions(uint64_t p_xr_version) {
	Dictionary result;
	for (auto ext : request_extensions) {
		uint64_t value = reinterpret_cast<uint64_t>(ext.value);
		result[ext.key] = (Variant)value;
	}
	return result;
}

uint64_t OpenXRPicoSpatialAnchorExtension::_set_system_properties_and_get_next_pointer(void *p_next_pointer) {
	if (bd_spatial_sensing_ext) {
		sensing_properties.next = p_next_pointer;
		sensing_properties.supportsSpatialSensing = XR_FALSE;
		p_next_pointer = &sensing_properties;
	}
	if (bd_spatial_anchor_ext) {
		anchor_properties.next = p_next_pointer;
		anchor_properties.supportsSpatialAnchor = XR_FALSE;
		p_next_pointer = &anchor_properties;
	}
	if (bd_spatial_anchor_sharing_ext) {
		sharing_properties.next = p_next_pointer;
		sharing_properties.supportsSpatialAnchorSharing = XR_FALSE;
		p_next_pointer = &sharing_properties;
	}
	return reinterpret_cast<uint64_t>(p_next_pointer);
}

void OpenXRPicoSpatialAnchorExtension::_on_instance_created(uint64_t p_instance) {
	instance = (XrInstance)p_instance;
	if (bd_spatial_sensing_ext && bd_spatial_anchor_ext) {
		anchor_functions_loaded = _load_anchor_functions();
	}
	if (anchor_functions_loaded && bd_spatial_anchor_sharing_ext) {
		sharing_functions_loaded = _load_sharing_functions();
	}
}

bool OpenXRPicoSpatialAnchorExtension::_load_anchor_functions() {
	GDEXTENSION_INIT_XR_FUNC_V(xrCreateSenseDataProviderBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrStartSenseDataProviderAsyncBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrStartSenseDataProviderCompleteBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrQuerySenseDataAsyncBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrQuerySenseDataCompleteBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrDestroySenseDataSnapshotBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrGetQueriedSenseDataBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrStopSenseDataProviderBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrDestroySenseDataProviderBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrCreateSpatialEntityAnchorBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrDestroyAnchorBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrCreateAnchorSpaceBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrCreateSpatialAnchorAsyncBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrCreateSpatialAnchorCompleteBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrPersistSpatialAnchorAsyncBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrPersistSpatialAnchorCompleteBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrUnpersistSpatialAnchorAsyncBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrUnpersistSpatialAnchorCompleteBD);
	// XR_EXT_future is enabled by Godot core; without it the BD async calls can't complete.
	GDEXTENSION_INIT_XR_FUNC_V(xrPollFutureEXT);
	GDEXTENSION_INIT_XR_FUNC_V(xrCancelFutureEXT);
	GDEXTENSION_INIT_XR_FUNC_V(xrLocateSpace);
	GDEXTENSION_INIT_XR_FUNC_V(xrDestroySpace);
	return true;
}

bool OpenXRPicoSpatialAnchorExtension::_load_sharing_functions() {
	GDEXTENSION_INIT_XR_FUNC_V(xrShareSpatialAnchorAsyncBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrShareSpatialAnchorCompleteBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrDownloadSharedSpatialAnchorAsyncBD);
	GDEXTENSION_INIT_XR_FUNC_V(xrDownloadSharedSpatialAnchorCompleteBD);
	return true;
}

void OpenXRPicoSpatialAnchorExtension::_on_instance_destroyed() {
	_destroy_session_objects();
	cleanup();
}

void OpenXRPicoSpatialAnchorExtension::_on_session_created(uint64_t p_session) {
	session = (XrSession)p_session;
	system_supports_anchor =
			bd_spatial_sensing_ext &&
			bd_spatial_anchor_ext &&
			anchor_functions_loaded &&
			sensing_properties.supportsSpatialSensing == XR_TRUE &&
			anchor_properties.supportsSpatialAnchor == XR_TRUE;
	system_supports_sharing =
			system_supports_anchor &&
			bd_spatial_anchor_sharing_ext &&
			sharing_functions_loaded &&
			sharing_properties.supportsSpatialAnchorSharing == XR_TRUE;

	UtilityFunctions::print(vformat("OpenXR: PICO spatial anchors supported: %s, sharing supported: %s",
			system_supports_anchor ? "yes" : "no", system_supports_sharing ? "yes" : "no"));

	if (system_supports_anchor) {
		start_provider();
	}
}

void OpenXRPicoSpatialAnchorExtension::_on_session_destroyed() {
	_destroy_session_objects();
	session = XR_NULL_HANDLE;
}

void OpenXRPicoSpatialAnchorExtension::_on_process() {
	if (provider == XR_NULL_HANDLE) {
		return;
	}

	_poll_start_future();

	// Signal handlers may submit new requests, so finish polling before emitting.
	LocalVector<Completion> completions;
	uint32_t i = 0;
	while (i < requests.size()) {
		Request &request = requests[i];
		bool ready = false;
		XrResult poll_result = _poll_future(request.future, ready);
		if (XR_SUCCEEDED(poll_result) && !ready) {
			i++;
			continue;
		}

		Completion completion;
		bool finished = true;
		if (XR_FAILED(poll_result)) {
			completion.id = request.id;
			completion.result = poll_result;
			completion.anchor_id = (request.operation == OPERATION_PERSIST || request.operation == OPERATION_UNPERSIST || request.operation == OPERATION_SHARE) ? request.anchor_id : 0;
			completion.uuid = _uuid_to_string(request.uuid);
		} else {
			finished = _finish_request(request, completion);
		}

		if (finished) {
			completions.push_back(completion);
			requests.remove_at(i);
		} else {
			i++;
		}
	}

	for (const Completion &completion : completions) {
		if (XR_FAILED(completion.result)) {
			WARN_PRINT(vformat("PICO spatial anchor request %d failed: %s", completion.id, get_openxr_api()->get_error_string(completion.result)));
		}
		emit_signal("request_completed", completion.id, (int64_t)completion.result, completion.anchor_id, completion.uuid);
	}
}

bool OpenXRPicoSpatialAnchorExtension::_on_event_polled(const void *p_event) {
	const XrEventDataBuffer *event = static_cast<const XrEventDataBuffer *>(p_event);
	if (event->type == XR_TYPE_EVENT_DATA_SENSE_DATA_PROVIDER_STATE_CHANGED_BD) {
		const XrEventDataSenseDataProviderStateChangedBD *state_event = reinterpret_cast<const XrEventDataSenseDataProviderStateChangedBD *>(p_event);
		if (provider == XR_NULL_HANDLE || state_event->provider != provider) {
			return false;
		}
		provider_running = state_event->newState == XR_SENSE_DATA_PROVIDER_STATE_RUNNING_BD;
		return true;
	}

	if (event->type == XR_TYPE_EVENT_DATA_SENSE_DATA_UPDATED_BD) {
		const XrEventDataSenseDataUpdatedBD *updated_event = reinterpret_cast<const XrEventDataSenseDataUpdatedBD *>(p_event);
		return provider != XR_NULL_HANDLE && updated_event->provider == provider;
	}

	return false;
}

bool OpenXRPicoSpatialAnchorExtension::is_anchor_supported() const {
	return system_supports_anchor;
}

bool OpenXRPicoSpatialAnchorExtension::is_sharing_supported() const {
	return system_supports_sharing;
}

bool OpenXRPicoSpatialAnchorExtension::is_ready() const {
	return provider_running;
}

bool OpenXRPicoSpatialAnchorExtension::start_provider() {
	if (!is_anchor_supported() || session == XR_NULL_HANDLE) {
		last_result = XR_ERROR_FEATURE_UNSUPPORTED;
		return false;
	}
	if (provider_running || start_future != XR_NULL_FUTURE_EXT) {
		return true;
	}

	XrResult result = XR_SUCCESS;
	if (provider == XR_NULL_HANDLE) {
		XrSenseDataProviderCreateInfoBD create_info = {
			XR_TYPE_SENSE_DATA_PROVIDER_CREATE_INFO_BD, // type
			nullptr, // next
			XR_SENSE_DATA_PROVIDER_TYPE_ANCHOR_BD, // providerType
		};
		result = xrCreateSenseDataProviderBD(session, &create_info, &provider);
		if (XR_FAILED(result)) {
			provider = XR_NULL_HANDLE;
		}
	}

	if (XR_SUCCEEDED(result)) {
		XrSenseDataProviderStartInfoBD start_info = {
			XR_TYPE_SENSE_DATA_PROVIDER_START_INFO_BD, // type
			nullptr, // next
		};
		result = xrStartSenseDataProviderAsyncBD(provider, &start_info, &start_future);
		if (XR_FAILED(result)) {
			start_future = XR_NULL_FUTURE_EXT;
		}
	}

	last_result = result;
	if (XR_FAILED(result)) {
		WARN_PRINT(vformat("Failed to start the PICO anchor data provider: %s", get_openxr_api()->get_error_string(result)));
		emit_signal("provider_ready", (int64_t)result);
		return false;
	}
	return true;
}

void OpenXRPicoSpatialAnchorExtension::_poll_start_future() {
	if (start_future == XR_NULL_FUTURE_EXT) {
		return;
	}

	bool ready = false;
	XrResult result = _poll_future(start_future, ready);
	if (XR_SUCCEEDED(result) && !ready) {
		return;
	}

	if (XR_SUCCEEDED(result)) {
		XrFutureCompletionEXT completion = {
			XR_TYPE_FUTURE_COMPLETION_EXT, // type
			nullptr, // next
			XR_SUCCESS, // futureResult
		};
		XrResult complete_result = xrStartSenseDataProviderCompleteBD(session, start_future, &completion);
		result = XR_FAILED(complete_result) ? complete_result : completion.futureResult;
	}

	start_future = XR_NULL_FUTURE_EXT;
	last_result = result;
	if (XR_SUCCEEDED(result)) {
		provider_running = true;
	} else {
		WARN_PRINT(vformat("The PICO anchor data provider failed to start: %s", get_openxr_api()->get_error_string(result)));
	}
	emit_signal("provider_ready", (int64_t)result);
}

XrResult OpenXRPicoSpatialAnchorExtension::_poll_future(XrFutureEXT p_future, bool &r_ready) const {
	XrFuturePollInfoEXT poll_info = {
		XR_TYPE_FUTURE_POLL_INFO_EXT, // type
		nullptr, // next
		p_future, // future
	};
	XrFuturePollResultEXT poll_result = {
		XR_TYPE_FUTURE_POLL_RESULT_EXT, // type
		nullptr, // next
		XR_FUTURE_STATE_PENDING_EXT, // state
	};
	XrResult result = xrPollFutureEXT(instance, &poll_info, &poll_result);
	r_ready = XR_SUCCEEDED(result) && poll_result.state == XR_FUTURE_STATE_READY_EXT;
	return result;
}

XrResult OpenXRPicoSpatialAnchorExtension::_check_ready(bool p_sharing) const {
	if (!is_anchor_supported() || (p_sharing && !is_sharing_supported())) {
		return XR_ERROR_FEATURE_UNSUPPORTED;
	}
	if (!provider_running) {
		return XR_ERROR_CALL_ORDER_INVALID;
	}
	return XR_SUCCESS;
}

bool OpenXRPicoSpatialAnchorExtension::_is_anchor_busy(int64_t p_anchor_id) const {
	for (const Request &request : requests) {
		if (request.anchor_id == p_anchor_id) {
			return true;
		}
	}
	return false;
}

int64_t OpenXRPicoSpatialAnchorExtension::_reject(XrResult p_result) {
	last_result = p_result;
	return 0;
}

int64_t OpenXRPicoSpatialAnchorExtension::_track(Operation p_operation, XrFutureEXT p_future, int64_t p_anchor_id, const XrUuidEXT &p_uuid) {
	Request request;
	request.operation = p_operation;
	request.future = p_future;
	request.id = next_request_id++;
	request.anchor_id = p_anchor_id;
	request.uuid = p_uuid;
	requests.push_back(request);
	last_result = XR_SUCCESS;
	return request.id;
}

int64_t OpenXRPicoSpatialAnchorExtension::create_anchor(const Transform3D &p_pose) {
	XrResult result = _check_ready(false);
	if (XR_FAILED(result)) {
		return _reject(result);
	}

	Quaternion quat = p_pose.basis.get_rotation_quaternion();
	Vector3 pos = p_pose.origin;
	XrSpatialAnchorCreateInfoBD info = {
		XR_TYPE_SPATIAL_ANCHOR_CREATE_INFO_BD, // type
		nullptr, // next
		(XrSpace)get_openxr_api()->get_play_space(), // space
		{
				{ (float)quat.x, (float)quat.y, (float)quat.z, (float)quat.w }, // orientation
				{ (float)pos.x, (float)pos.y, (float)pos.z }, // position
		}, // pose
		(XrTime)get_openxr_api()->get_predicted_display_time(), // time
	};

	XrFutureEXT future = XR_NULL_FUTURE_EXT;
	result = xrCreateSpatialAnchorAsyncBD(provider, &info, &future);
	if (XR_FAILED(result)) {
		return _reject(result);
	}
	return _track(OPERATION_CREATE, future, 0, XrUuidEXT{});
}

int64_t OpenXRPicoSpatialAnchorExtension::persist_anchor(int64_t p_anchor_id) {
	return _submit_anchor_operation(OPERATION_PERSIST, p_anchor_id);
}

int64_t OpenXRPicoSpatialAnchorExtension::unpersist_anchor(int64_t p_anchor_id) {
	return _submit_anchor_operation(OPERATION_UNPERSIST, p_anchor_id);
}

int64_t OpenXRPicoSpatialAnchorExtension::share_anchor(int64_t p_anchor_id) {
	return _submit_anchor_operation(OPERATION_SHARE, p_anchor_id);
}

int64_t OpenXRPicoSpatialAnchorExtension::_submit_anchor_operation(Operation p_operation, int64_t p_anchor_id) {
	XrResult result = _check_ready(p_operation == OPERATION_SHARE);
	if (XR_FAILED(result)) {
		return _reject(result);
	}

	const Anchor *anchor = anchors.getptr(p_anchor_id);
	if (anchor == nullptr) {
		return _reject(XR_ERROR_HANDLE_INVALID);
	}

	XrFutureEXT future = XR_NULL_FUTURE_EXT;
	switch (p_operation) {
		case OPERATION_PERSIST: {
			XrSpatialAnchorPersistInfoBD info = {
				XR_TYPE_SPATIAL_ANCHOR_PERSIST_INFO_BD, // type
				nullptr, // next
				XR_PERSISTENCE_LOCATION_LOCAL_BD, // location
				anchor->anchor, // anchor
			};
			result = xrPersistSpatialAnchorAsyncBD(provider, &info, &future);
		} break;
		case OPERATION_UNPERSIST: {
			XrSpatialAnchorUnpersistInfoBD info = {
				XR_TYPE_SPATIAL_ANCHOR_UNPERSIST_INFO_BD, // type
				nullptr, // next
				XR_PERSISTENCE_LOCATION_LOCAL_BD, // location
				anchor->anchor, // anchor
			};
			result = xrUnpersistSpatialAnchorAsyncBD(provider, &info, &future);
		} break;
		case OPERATION_SHARE: {
			XrSpatialAnchorShareInfoBD info = {
				XR_TYPE_SPATIAL_ANCHOR_SHARE_INFO_BD, // type
				nullptr, // next
				anchor->anchor, // anchor
			};
			result = xrShareSpatialAnchorAsyncBD(provider, &info, &future);
		} break;
		default:
			ERR_FAIL_V_MSG(_reject(XR_ERROR_VALIDATION_FAILURE), "Unexpected PICO anchor operation.");
	}

	if (XR_FAILED(result)) {
		return _reject(result);
	}
	return _track(p_operation, future, p_anchor_id, anchor->uuid);
}

int64_t OpenXRPicoSpatialAnchorExtension::load_anchor(const String &p_uuid) {
	XrResult result = _check_ready(false);
	if (XR_FAILED(result)) {
		return _reject(result);
	}

	XrUuidEXT uuid;
	if (!_parse_uuid(p_uuid, uuid)) {
		return _reject(XR_ERROR_VALIDATION_FAILURE);
	}

	XrFutureEXT future = XR_NULL_FUTURE_EXT;
	result = _start_uuid_query(uuid, &future);
	if (XR_FAILED(result)) {
		return _reject(result);
	}
	return _track(OPERATION_QUERY, future, 0, uuid);
}

int64_t OpenXRPicoSpatialAnchorExtension::load_shared_anchor(const String &p_uuid) {
	XrResult result = _check_ready(true);
	if (XR_FAILED(result)) {
		return _reject(result);
	}

	XrUuidEXT uuid;
	if (!_parse_uuid(p_uuid, uuid)) {
		return _reject(XR_ERROR_VALIDATION_FAILURE);
	}

	XrSharedSpatialAnchorDownloadInfoBD info = {
		XR_TYPE_SHARED_SPATIAL_ANCHOR_DOWNLOAD_INFO_BD, // type
		nullptr, // next
		uuid, // uuid
	};
	XrFutureEXT future = XR_NULL_FUTURE_EXT;
	result = xrDownloadSharedSpatialAnchorAsyncBD(provider, &info, &future);
	if (XR_FAILED(result)) {
		return _reject(result);
	}
	return _track(OPERATION_DOWNLOAD, future, 0, uuid);
}

XrResult OpenXRPicoSpatialAnchorExtension::_start_uuid_query(const XrUuidEXT &p_uuid, XrFutureEXT *r_future) {
	XrSenseDataFilterUuidBD filter = {
		XR_TYPE_SENSE_DATA_FILTER_UUID_BD, // type
		nullptr, // next
		1, // uuidCount
		&p_uuid, // uuids
	};
	XrSenseDataQueryInfoBD query_info = {
		XR_TYPE_SENSE_DATA_QUERY_INFO_BD, // type
		&filter, // next
	};
	return xrQuerySenseDataAsyncBD(provider, &query_info, r_future);
}

bool OpenXRPicoSpatialAnchorExtension::_finish_request(Request &p_request, Completion &r_completion) {
	r_completion.id = p_request.id;
	r_completion.anchor_id = 0;
	r_completion.uuid = _uuid_to_string(p_request.uuid);

	switch (p_request.operation) {
		case OPERATION_CREATE: {
			XrSpatialAnchorCreateCompletionBDv2 completion = {
				XR_TYPE_SPATIAL_ANCHOR_CREATE_COMPLETION_BD, // type
				nullptr, // next
				XR_SUCCESS, // futureResult
				{}, // uuid
				XR_NULL_HANDLE, // anchor
			};
			XrResult result = xrCreateSpatialAnchorCompleteBD(provider, p_request.future, reinterpret_cast<XrSpatialAnchorCreateCompletionBD *>(&completion));
			r_completion.result = XR_FAILED(result) ? result : completion.futureResult;
			r_completion.uuid = "";
			if (XR_SUCCEEDED(r_completion.result)) {
				r_completion.result = _register_anchor(completion.anchor, completion.uuid, r_completion.anchor_id);
				if (XR_SUCCEEDED(r_completion.result)) {
					r_completion.uuid = _uuid_to_string(completion.uuid);
				}
			}
			return true;
		}

		case OPERATION_PERSIST:
		case OPERATION_UNPERSIST:
		case OPERATION_SHARE:
		case OPERATION_DOWNLOAD: {
			XrFutureCompletionEXT completion = {
				XR_TYPE_FUTURE_COMPLETION_EXT, // type
				nullptr, // next
				XR_SUCCESS, // futureResult
			};
			XrResult result = XR_SUCCESS;
			if (p_request.operation == OPERATION_PERSIST) {
				result = xrPersistSpatialAnchorCompleteBD(provider, p_request.future, &completion);
			} else if (p_request.operation == OPERATION_UNPERSIST) {
				result = xrUnpersistSpatialAnchorCompleteBD(provider, p_request.future, &completion);
			} else if (p_request.operation == OPERATION_SHARE) {
				result = xrShareSpatialAnchorCompleteBD(provider, p_request.future, &completion);
			} else {
				result = xrDownloadSharedSpatialAnchorCompleteBD(provider, p_request.future, &completion);
			}
			r_completion.result = XR_FAILED(result) ? result : completion.futureResult;

			if (p_request.operation != OPERATION_DOWNLOAD) {
				r_completion.anchor_id = p_request.anchor_id;
				return true;
			}

			if (XR_SUCCEEDED(r_completion.result)) {
				// The shared anchor is now in local storage; load it like a persisted one.
				XrFutureEXT future = XR_NULL_FUTURE_EXT;
				r_completion.result = _start_uuid_query(p_request.uuid, &future);
				if (XR_SUCCEEDED(r_completion.result)) {
					p_request.operation = OPERATION_QUERY;
					p_request.future = future;
					return false;
				}
			}
			return true;
		}

		case OPERATION_QUERY: {
			XrSenseDataQueryCompletionBD completion = {
				XR_TYPE_SENSE_DATA_QUERY_COMPLETION_BD, // type
				nullptr, // next
				XR_SUCCESS, // futureResult
				XR_NULL_HANDLE, // snapshot
			};
			XrResult result = xrQuerySenseDataCompleteBD(provider, p_request.future, &completion);
			r_completion.result = XR_FAILED(result) ? result : completion.futureResult;
			if (XR_SUCCEEDED(r_completion.result)) {
				r_completion.result = _resolve_snapshot(completion.snapshot, p_request.uuid, r_completion.anchor_id);
			}
			if (completion.snapshot != XR_NULL_HANDLE) {
				xrDestroySenseDataSnapshotBD(completion.snapshot);
			}
			return true;
		}
	}

	r_completion.result = XR_ERROR_VALIDATION_FAILURE;
	return true;
}

XrResult OpenXRPicoSpatialAnchorExtension::_resolve_snapshot(XrSenseDataSnapshotBD p_snapshot, const XrUuidEXT &p_uuid, int64_t &r_anchor_id) {
	XrQueriedSenseDataGetInfoBD get_info = {
		XR_TYPE_QUERIED_SENSE_DATA_GET_INFO_BD, // type
		nullptr, // next
	};
	XrQueriedSenseDataBD data = {
		XR_TYPE_QUERIED_SENSE_DATA_BD, // type
		nullptr, // next
		0, // stateCapacityInput
		0, // stateCountOutput
		nullptr, // states
	};
	XrResult result = xrGetQueriedSenseDataBD(p_snapshot, &get_info, &data);
	if (XR_FAILED(result)) {
		return result;
	}
	if (data.stateCountOutput == 0) {
		return XR_ERROR_SPATIAL_ANCHOR_NOT_FOUND_BD;
	}

	LocalVector<XrSpatialEntityStateBD> states;
	states.resize(data.stateCountOutput);
	for (XrSpatialEntityStateBD &state : states) {
		state = { XR_TYPE_SPATIAL_ENTITY_STATE_BD, nullptr, 0, 0, {} };
	}
	data.stateCapacityInput = states.size();
	data.states = states.ptr();
	result = xrGetQueriedSenseDataBD(p_snapshot, &get_info, &data);
	if (XR_FAILED(result)) {
		return result;
	}

	for (uint32_t i = 0; i < data.stateCountOutput && i < states.size(); i++) {
		if (memcmp(states[i].uuid.data, p_uuid.data, XR_UUID_SIZE) != 0) {
			continue;
		}

		XrSpatialEntityAnchorCreateInfoBD create_info = {
			XR_TYPE_SPATIAL_ENTITY_ANCHOR_CREATE_INFO_BD, // type
			nullptr, // next
			p_snapshot, // snapshot
			states[i].entityId, // entityId
		};
		XrAnchorBD anchor = XR_NULL_HANDLE;
		result = xrCreateSpatialEntityAnchorBD(provider, &create_info, &anchor);
		if (XR_FAILED(result)) {
			return result;
		}
		return _register_anchor(anchor, p_uuid, r_anchor_id);
	}

	return XR_ERROR_SPATIAL_ANCHOR_NOT_FOUND_BD;
}

XrResult OpenXRPicoSpatialAnchorExtension::_register_anchor(XrAnchorBD p_anchor, const XrUuidEXT &p_uuid, int64_t &r_anchor_id) {
	// The XrSpace is created on the first locate_anchor() call, so create, persist and
	// share never depend on xrCreateAnchorSpaceBD.
	Anchor anchor;
	anchor.anchor = p_anchor;
	anchor.uuid = p_uuid;
	r_anchor_id = next_anchor_id++;
	anchors[r_anchor_id] = anchor;
	return XR_SUCCESS;
}

Variant OpenXRPicoSpatialAnchorExtension::locate_anchor(int64_t p_anchor_id) {
	Anchor *anchor = anchors.getptr(p_anchor_id);
	if (anchor == nullptr || session == XR_NULL_HANDLE) {
		return Variant();
	}

	if (anchor->space == XR_NULL_HANDLE) {
		XrAnchorSpaceCreateInfoBD create_info = {
			XR_TYPE_ANCHOR_SPACE_CREATE_INFO_BD, // type
			nullptr, // next
			anchor->anchor, // anchor
			{ { 0.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } }, // poseInAnchorSpace
		};
		XrResult result = xrCreateAnchorSpaceBD(session, &create_info, &anchor->space);
		if (XR_FAILED(result)) {
			anchor->space = XR_NULL_HANDLE;
			last_result = result;
			return Variant();
		}
	}

	XrSpaceLocation location = {
		XR_TYPE_SPACE_LOCATION, // type
		nullptr, // next
		0, // locationFlags
		{ { 0.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } }, // pose
	};
	XrResult result = xrLocateSpace(anchor->space, (XrSpace)get_openxr_api()->get_play_space(), (XrTime)get_openxr_api()->get_predicted_display_time(), &location);
	if (XR_FAILED(result) ||
			!(location.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT) ||
			!(location.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) {
		return Variant();
	}

	return Transform3D(
			Basis(Quaternion(location.pose.orientation.x, location.pose.orientation.y, location.pose.orientation.z, location.pose.orientation.w)),
			Vector3(location.pose.position.x, location.pose.position.y, location.pose.position.z));
}

String OpenXRPicoSpatialAnchorExtension::get_anchor_uuid(int64_t p_anchor_id) const {
	const Anchor *anchor = anchors.getptr(p_anchor_id);
	return anchor == nullptr ? String() : _uuid_to_string(anchor->uuid);
}

bool OpenXRPicoSpatialAnchorExtension::release_anchor(int64_t p_anchor_id) {
	Anchor *anchor = anchors.getptr(p_anchor_id);
	if (anchor == nullptr) {
		last_result = XR_ERROR_HANDLE_INVALID;
		return false;
	}
	if (_is_anchor_busy(p_anchor_id)) {
		last_result = XR_ERROR_CALL_ORDER_INVALID;
		return false;
	}

	if (anchor->space != XR_NULL_HANDLE) {
		xrDestroySpace(anchor->space);
	}
	if (anchor->anchor != XR_NULL_HANDLE) {
		xrDestroyAnchorBD(anchor->anchor);
	}
	anchors.erase(p_anchor_id);
	last_result = XR_SUCCESS;
	return true;
}

int64_t OpenXRPicoSpatialAnchorExtension::get_last_result_code() const {
	return (int64_t)last_result;
}

String OpenXRPicoSpatialAnchorExtension::get_last_result_string() {
	Ref<OpenXRAPIExtension> openxr_api = get_openxr_api();
	return openxr_api.is_valid() ? openxr_api->get_error_string(last_result) : String::num_int64((int64_t)last_result);
}

void OpenXRPicoSpatialAnchorExtension::_cancel_future(XrFutureEXT p_future) {
	if (p_future == XR_NULL_FUTURE_EXT) {
		return;
	}
	XrFutureCancelInfoEXT cancel_info = {
		XR_TYPE_FUTURE_CANCEL_INFO_EXT, // type
		nullptr, // next
		p_future, // future
	};
	xrCancelFutureEXT(instance, &cancel_info);
}

void OpenXRPicoSpatialAnchorExtension::_destroy_session_objects() {
	// Pending requests are dropped without a request_completed signal.
	for (const Request &request : requests) {
		_cancel_future(request.future);
	}
	requests.clear();

	_cancel_future(start_future);
	start_future = XR_NULL_FUTURE_EXT;

	for (const KeyValue<int64_t, Anchor> &E : anchors) {
		if (E.value.space != XR_NULL_HANDLE) {
			xrDestroySpace(E.value.space);
		}
		if (E.value.anchor != XR_NULL_HANDLE) {
			xrDestroyAnchorBD(E.value.anchor);
		}
	}
	anchors.clear();

	if (provider != XR_NULL_HANDLE) {
		if (provider_running) {
			xrStopSenseDataProviderBD(provider);
		}
		xrDestroySenseDataProviderBD(provider);
		provider = XR_NULL_HANDLE;
	}
	provider_running = false;
}

bool OpenXRPicoSpatialAnchorExtension::_parse_uuid(const String &p_uuid, XrUuidEXT &r_uuid) {
	String normalized = p_uuid.strip_edges().to_lower();
	if (normalized.length() == 32) {
		normalized = normalized.substr(0, 8) + "-" +
				normalized.substr(8, 4) + "-" +
				normalized.substr(12, 4) + "-" +
				normalized.substr(16, 4) + "-" +
				normalized.substr(20, 12);
	}
	if (normalized.length() != 36) {
		return false;
	}

	r_uuid = OpenXRUtilities::string_name_to_uuid(StringName(normalized));
	return OpenXRUtilities::uuid_to_string_name(r_uuid) == StringName(normalized);
}

String OpenXRPicoSpatialAnchorExtension::_uuid_to_string(const XrUuidEXT &p_uuid) {
	return String(OpenXRUtilities::uuid_to_string_name(p_uuid));
}

// Resets state without calling into OpenXR, which may already be gone.
void OpenXRPicoSpatialAnchorExtension::cleanup() {
	requests.clear();
	anchors.clear();
	provider = XR_NULL_HANDLE;
	start_future = XR_NULL_FUTURE_EXT;
	provider_running = false;
	session = XR_NULL_HANDLE;
	instance = XR_NULL_HANDLE;
	bd_spatial_sensing_ext = false;
	bd_spatial_anchor_ext = false;
	bd_spatial_anchor_sharing_ext = false;
	anchor_functions_loaded = false;
	sharing_functions_loaded = false;
	system_supports_anchor = false;
	system_supports_sharing = false;
	last_result = XR_SUCCESS;

	sensing_properties.next = nullptr;
	sensing_properties.supportsSpatialSensing = XR_FALSE;
	anchor_properties.next = nullptr;
	anchor_properties.supportsSpatialAnchor = XR_FALSE;
	sharing_properties.next = nullptr;
	sharing_properties.supportsSpatialAnchorSharing = XR_FALSE;

	xrCreateSenseDataProviderBD_ptr = nullptr;
	xrStartSenseDataProviderAsyncBD_ptr = nullptr;
	xrStartSenseDataProviderCompleteBD_ptr = nullptr;
	xrQuerySenseDataAsyncBD_ptr = nullptr;
	xrQuerySenseDataCompleteBD_ptr = nullptr;
	xrDestroySenseDataSnapshotBD_ptr = nullptr;
	xrGetQueriedSenseDataBD_ptr = nullptr;
	xrStopSenseDataProviderBD_ptr = nullptr;
	xrDestroySenseDataProviderBD_ptr = nullptr;
	xrCreateSpatialEntityAnchorBD_ptr = nullptr;
	xrDestroyAnchorBD_ptr = nullptr;
	xrCreateAnchorSpaceBD_ptr = nullptr;
	xrCreateSpatialAnchorAsyncBD_ptr = nullptr;
	xrCreateSpatialAnchorCompleteBD_ptr = nullptr;
	xrPersistSpatialAnchorAsyncBD_ptr = nullptr;
	xrPersistSpatialAnchorCompleteBD_ptr = nullptr;
	xrUnpersistSpatialAnchorAsyncBD_ptr = nullptr;
	xrUnpersistSpatialAnchorCompleteBD_ptr = nullptr;
	xrShareSpatialAnchorAsyncBD_ptr = nullptr;
	xrShareSpatialAnchorCompleteBD_ptr = nullptr;
	xrDownloadSharedSpatialAnchorAsyncBD_ptr = nullptr;
	xrDownloadSharedSpatialAnchorCompleteBD_ptr = nullptr;
	xrPollFutureEXT_ptr = nullptr;
	xrCancelFutureEXT_ptr = nullptr;
	xrLocateSpace_ptr = nullptr;
	xrDestroySpace_ptr = nullptr;
}
