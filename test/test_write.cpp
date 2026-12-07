#define CGLTF_IMPLEMENTATION
#define CGLTF_WRITE_IMPLEMENTATION
#include "../cgltf_write.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

struct node_visibility_test
{
	const char* json;
	bool has_visibility;
	bool visible;
	bool has_light;
};

static bool check_node_visibility(const cgltf_data* data, const node_visibility_test& test)
{
	if (data->nodes_count != 1)
	{
		return false;
	}

	const cgltf_node* node = &data->nodes[0];
	if (bool(node->has_visibility) != test.has_visibility ||
		(test.has_visibility && bool(node->visibility.visible) != test.visible) ||
		(node->light != NULL) != test.has_light)
	{
		return false;
	}

	bool visibility_used = false;
	bool lights_used = false;
	for (cgltf_size i = 0; i < data->extensions_used_count; ++i)
	{
		visibility_used = visibility_used || strcmp(data->extensions_used[i], "KHR_node_visibility") == 0;
		lights_used = lights_used || strcmp(data->extensions_used[i], "KHR_lights_punctual") == 0;
	}

	return visibility_used == test.has_visibility && lights_used == test.has_light;
}

static int test_node_visibility()
{
	const node_visibility_test tests[] = {
		{ R"({"asset":{"version":"2.0"},"nodes":[{}]})", false, true, false },
		{ R"({"asset":{"version":"2.0"},"extensionsUsed":["KHR_node_visibility"],"nodes":[{"extensions":{"KHR_node_visibility":{}}}]})", true, true, false },
		{ R"({"asset":{"version":"2.0"},"extensionsUsed":["KHR_node_visibility"],"nodes":[{"extensions":{"KHR_node_visibility":{"visible":true}}}]})", true, true, false },
		{ R"({"asset":{"version":"2.0"},"extensionsUsed":["KHR_node_visibility"],"nodes":[{"extensions":{"KHR_node_visibility":{"visible":false,"extras":{"unused":[1]}}}}]})", true, false, false },
		{ R"({"asset":{"version":"2.0"},"extensionsUsed":["KHR_node_visibility","KHR_lights_punctual"],"extensions":{"KHR_lights_punctual":{"lights":[{"type":"point"}]}},"nodes":[{"extensions":{"KHR_node_visibility":{"visible":true},"KHR_lights_punctual":{"light":0}}}]})", true, true, true },
	};

	cgltf_options options = {};
	for (const node_visibility_test& test : tests)
	{
		cgltf_data* data0 = NULL;
		cgltf_result result = cgltf_parse(&options, test.json, strlen(test.json), &data0);
		if (result != cgltf_result_success)
		{
			return result;
		}

		bool valid = check_node_visibility(data0, test);
		cgltf_size size = cgltf_write(&options, NULL, 0, data0);
		char* buffer = (char*)malloc(size);
		cgltf_data* data1 = NULL;
		valid = valid && size > 0 && buffer &&
			cgltf_write(&options, buffer, size, data0) == size &&
			cgltf_parse(&options, buffer, size - 1, &data1) == cgltf_result_success &&
			check_node_visibility(data1, test);

		cgltf_free(data1);
		free(buffer);
		cgltf_free(data0);

		if (!valid)
		{
			fprintf(stderr, "Node visibility mismatch: %s\n", test.json);
			return -1;
		}
	}

	return cgltf_result_success;
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		return test_node_visibility();
	}

	cgltf_options options = {};
	cgltf_data* data0 = NULL;
	cgltf_result result = cgltf_parse_file(&options, argv[1], &data0);

	// Silently skip over files that are unreadable since this is a writing test.
	if (result != cgltf_result_success)
	{
		return cgltf_result_success;
	}

	result = cgltf_write_file(&options, "out.gltf", data0);
	if (result != cgltf_result_success)
	{
		return result;
	}
	cgltf_data* data1 = NULL;
	result = cgltf_parse_file(&options, "out.gltf", &data1);
	if (result != cgltf_result_success)
	{
		return result;
	}
	if (data0->meshes_count != data1->meshes_count) {
		return -1;
	}
	cgltf_free(data1);
	cgltf_free(data0);
	return cgltf_result_success;
}
