/***
 * Helper to derived protobuf objects
 */
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "varint.h"
#include "protobuf.h"

static int varint_len_bound(const unsigned char* buffer, size_t buffer_length, int* bounded_length) {
	if (buffer == NULL || buffer_length == 0)
		return 0;
	*bounded_length = buffer_length > INT_MAX ? INT_MAX : (int)buffer_length;
	return 1;
}

int protobuf_encode_length_delimited(int field_number, enum WireType field_type, const char* incoming, size_t incoming_length,
		unsigned char* buffer, size_t max_buffer_length, size_t* bytes_written)
{
	if (field_number <= 0 || buffer == NULL || bytes_written == NULL ||
	    (incoming == NULL && incoming_length > 0))
		return 0;
	unsigned long long field = ((unsigned long long)field_number << 3) | (unsigned long long)field_type;
	size_t tag_len = (size_t)varint_encoding_length(field);
	size_t len_len = (size_t)varint_encoding_length(incoming_length);
	if (max_buffer_length < tag_len + len_len || incoming_length > max_buffer_length - tag_len - len_len)
		return 0;
	size_t bytes_processed = 0;
	*bytes_written = 0;
	varint_encode(field, buffer, (int)(tag_len + len_len), &bytes_processed);
	*bytes_written += bytes_processed;
	varint_encode(incoming_length, &buffer[*bytes_written], (int)len_len, &bytes_processed);
	*bytes_written += bytes_processed;
	if (incoming_length > 0) {
		memcpy(&buffer[*bytes_written], incoming, incoming_length);
		*bytes_written += incoming_length;
	}
	return 1;
}

int protobuf_decode_length_delimited(const unsigned char* buffer, size_t buffer_length, char** results, size_t *results_length, size_t* bytes_read) {
	if (bytes_read == NULL)
		return 0;
	*bytes_read = 0;
	if (results == NULL || results_length == NULL)
		return 0;
	*results = NULL;
	*results_length = 0;
	int bounded_length = 0;
	if (!varint_len_bound(buffer, buffer_length, &bounded_length))
		return 0;
	size_t len_bytes = 0;
	unsigned long long field_size = varint_decode(buffer, bounded_length, &len_bytes);
	if (len_bytes == 0 || field_size > buffer_length - len_bytes)
		return 0;
	char* out = malloc(field_size > 0 ? (size_t)field_size : 1);
	if (out == NULL)
		return 0;
	if (field_size > 0)
		memcpy(out, buffer + len_bytes, (size_t)field_size);
	*results = out;
	*bytes_read = len_bytes + (size_t)field_size;
	*results_length = (size_t)field_size;
	return 1;
}


/***
 * encode a string into the buffer
 * @param field_number the field number
 * @param field_type the field type
 * @param incoming the string value
 * @param buffer the pointer to where to place the encoded value
 * @param max_buffer_length the buffer length remaining
 * @param bytes_written the number of bytes written
 * @returns true(1) on success
 */
int protobuf_encode_string(int field_number, enum WireType field_type, const char* incoming, unsigned char* buffer,
		size_t max_buffer_length, size_t* bytes_written) {
	if (incoming == NULL)
		return 0;
	return protobuf_encode_length_delimited(field_number, field_type, incoming, strlen(incoming), buffer, max_buffer_length, bytes_written);
}

/***
 * encode a varint into the buffer
 * @param field_number the field number
 * @param field_type the field type
 * @param incoming the value
 * @param buffer the pointer to where to place the encoded value
 * @param max_buffer_length the buffer length remaining
 * @param bytes_written the number of bytes written
 * @returns true(1) on success
 */
int protobuf_encode_varint(int field_number, enum WireType field_type, unsigned long long incoming, unsigned char* buffer,
		size_t max_buffer_length, size_t* bytes_written) {
	if (field_number <= 0 || buffer == NULL || bytes_written == NULL)
		return 0;
	unsigned long long field = ((unsigned long long)field_number << 3) | (unsigned long long)field_type;
	size_t tag_len = (size_t)varint_encoding_length(field);
	size_t val_len = (size_t)varint_encoding_length(incoming);
	if (max_buffer_length < tag_len + val_len)
		return 0;
	size_t bytes_processed = 0;
	*bytes_written = 0;
	varint_encode(field, buffer, (int)tag_len, &bytes_processed);
	*bytes_written += bytes_processed;
	varint_encode(incoming, &buffer[*bytes_written], (int)val_len, &bytes_processed);
	*bytes_written += bytes_processed;
	return 1;
}

int protobuf_decode_varint(const unsigned char* buffer, size_t buffer_length, unsigned long long* results, size_t* bytes_read) {
	if (bytes_read == NULL)
		return 0;
	*bytes_read = 0;
	if (results == NULL)
		return 0;
	int bounded_length = 0;
	if (!varint_len_bound(buffer, buffer_length, &bounded_length))
		return 0;
	unsigned long long value = varint_decode(buffer, bounded_length, bytes_read);
	if (*bytes_read == 0)
		return 0;
	*results = value;
	return 1;
}

/**
 * Pull a string from the protobuf buffer
 * @param the buffer, positioned at the field size
 * @param buffer_length the buffer length
 * @param results the results (NOTE: will allocate memory)
 * @param bytes_read the number of bytes read
 * @returns true(1) on success
 */
int protobuf_decode_string(const unsigned char* buffer, size_t buffer_length, char** results, size_t* bytes_read) {
	if (bytes_read == NULL)
		return 0;
	*bytes_read = 0;
	if (results == NULL)
		return 0;
	*results = NULL;
	int bounded_length = 0;
	if (!varint_len_bound(buffer, buffer_length, &bounded_length))
		return 0;
	size_t len_bytes = 0;
	unsigned long long length = varint_decode(buffer, bounded_length, &len_bytes);
	if (len_bytes == 0 || length > buffer_length - len_bytes || length == UINT64_MAX)
		return 0;
	char* out = malloc((size_t)length + 1);
	if (out == NULL)
		return 0;
	if (length > 0)
		memcpy(out, buffer + len_bytes, (size_t)length);
	out[length] = 0;
	*results = out;
	*bytes_read = len_bytes + (size_t)length;
	return 1;
}

/***
 * retrieve field number and field type from current buffer at position 0
 * @param buffer the incoming buffer
 * @param buffer_length the length of the buffer
 * @param field_no the resultant field number
 * @param field_type the field type
 * @param bytes_read the number of bytes read from the buffer
 */
int protobuf_decode_field_and_type(const unsigned char* buffer, int buffer_length, int *field_no, enum WireType *field_type, size_t* bytes_read) {
	if (bytes_read == NULL)
		return 0;
	*bytes_read = 0;
	if (buffer == NULL || buffer_length <= 0 || field_no == NULL || field_type == NULL)
		return 0;
	unsigned long long field = varint_decode(buffer, buffer_length, bytes_read);
	unsigned long long number = field >> 3;
	unsigned long long wire = field & 7;
	if (*bytes_read == 0 || number == 0 || number > 0x1fffffffULL)
		return 0;
	if (wire != WIRETYPE_VARINT && wire != WIRETYPE_64BIT &&
	    wire != WIRETYPE_LENGTH_DELIMITED && wire != WIRETYPE_32BIT)
		return 0;
	*field_no = (int)number;
	*field_type = (enum WireType)wire;
	return 1;
}



