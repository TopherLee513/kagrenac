extends Node
class_name NifSchemaLoader

signal completed(result: Dictionary)

# Pin the schema snapshot already used by Sunder. The digest prevents a changed
# upstream response from silently changing the binary parser's format rules.
const SCHEMA_URL := "https://raw.githubusercontent.com/TopherLee513/kagrenac/832fe861b2e949bbe6b96e4a0ae19ba53b93f80b/third_party/nif.xml"
const SCHEMA_SHA256 := "d6b76a83ea5fbadd21da5f06348b236a1c43da6bb76d108a2e8b749c22618dd6"
const SCHEMA_PATH := "user://nif.xml"
const TEMP_PATH := "user://nif.xml.download"

var _request: HTTPRequest
var _complete := false
var _result: Dictionary = {"ok": false, "message": "NIF schema initialization has not started."}
var _has_valid_cache := false


func _ready() -> void:
	if OS.get_name() != "Android":
		_set_result(true, "NIF schema uses the platform's installed runtime data.")
		return
	_request = HTTPRequest.new()
	_request.timeout = 25.0
	_request.max_redirects = 4
	_request.body_size_limit = 2 * 1024 * 1024
	_request.request_completed.connect(_on_request_completed)
	add_child(_request)
	_has_valid_cache = _is_valid_schema(SCHEMA_PATH)
	if _has_valid_cache:
		_set_result(true, "Cached NIF schema is ready.")
	var error := _request.request(SCHEMA_URL)
	if error != OK:
		if not _has_valid_cache:
			_set_result(false, "Could not start NIF schema download (error %d). Check the device's internet connection." % error)
		else:
			push_warning("Could not refresh cached nif.xml (request error %d); using the verified cache." % error)


func schema_path() -> String:
	return ProjectSettings.globalize_path(SCHEMA_PATH)


func wait_until_ready() -> Dictionary:
	while not _complete:
		await completed
	return _result


func is_ready() -> bool:
	return bool(_result.get("ok", false))


func _on_request_completed(result: int, response_code: int, _headers: PackedStringArray, body: PackedByteArray) -> void:
	if result != HTTPRequest.RESULT_SUCCESS or response_code != 200:
		var message := "NIF schema download failed (network result %d, HTTP %d)." % [result, response_code]
		if _has_valid_cache:
			push_warning("%s Using the verified cached nif.xml." % message)
		else:
			_set_result(false, message + " Connect to the internet and retry before loading meshes.")
		return
	if not _valid_schema_bytes(body):
		if not _has_valid_cache:
			_set_result(false, "Downloaded nif.xml failed its pinned SHA-256 or XML validation.")
		else:
			push_warning("Downloaded nif.xml did not match the pinned schema; keeping the verified cache.")
		return
	var file := FileAccess.open(TEMP_PATH, FileAccess.WRITE)
	if file == null:
		if not _has_valid_cache:
			_set_result(false, "Cannot write user://nif.xml: %s" % error_string(FileAccess.get_open_error()))
		return
	file.store_buffer(body)
	file.close()
	var destination := ProjectSettings.globalize_path(SCHEMA_PATH)
	var temporary := ProjectSettings.globalize_path(TEMP_PATH)
	var backup := ProjectSettings.globalize_path("user://nif.xml.previous")
	if FileAccess.file_exists("user://nif.xml.previous"):
		DirAccess.remove_absolute(backup)
	var moved_old := false
	if FileAccess.file_exists(SCHEMA_PATH):
		moved_old = DirAccess.rename_absolute(destination, backup) == OK
		if not moved_old:
			DirAccess.remove_absolute(temporary)
			if not _has_valid_cache:
				_set_result(false, "Cannot replace cached user://nif.xml with the verified download.")
			return
	var rename_error := DirAccess.rename_absolute(temporary, destination)
	if rename_error != OK:
		if moved_old:
			DirAccess.rename_absolute(backup, destination)
		DirAccess.remove_absolute(ProjectSettings.globalize_path(TEMP_PATH))
		if not _has_valid_cache:
			_set_result(false, "Cannot install downloaded nif.xml into user:// (error %d)." % rename_error)
		return
	if moved_old:
		DirAccess.remove_absolute(backup)
	_has_valid_cache = true
	_set_result(true, "Verified nif.xml downloaded and installed in user://nif.xml.")


func _is_valid_schema(path: String) -> bool:
	if not FileAccess.file_exists(path):
		return false
	return _valid_schema_bytes(FileAccess.get_file_as_bytes(path))


func _valid_schema_bytes(bytes: PackedByteArray) -> bool:
	if bytes.is_empty() or bytes.size() > 2 * 1024 * 1024:
		return false
	var hashing := HashingContext.new()
	if hashing.start(HashingContext.HASH_SHA256) != OK:
		return false
	hashing.update(bytes)
	if hashing.finish().hex_encode() != SCHEMA_SHA256:
		return false
	var xml := bytes.get_string_from_utf8()
	return xml.contains("<niftoolsxml") and xml.contains("<niobject")


func _set_result(ok: bool, message: String) -> void:
	_result = {"ok": ok, "message": message}
	_complete = true
	completed.emit(_result)
