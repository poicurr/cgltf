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

static bool check_animation_pointer(cgltf_data* data, bool required)
{
	const char* pointers[] = {
		R"(/nodes/0/weights)",
		R"(/nodes/0/extensions/KHR_node_visibility/visible)",
		R"(/materials/0/pbrMetallicRoughness/baseColorFactor)",
		R"(/nodes/0/extras/a~1b~0c\")",
		R"(/nodes/0/scale)",
	};

	if (cgltf_validate(data) != cgltf_result_success || data->animations_count != 1 ||
		data->animations[0].channels_count != 6 || data->animations[0].samplers_count != 6 ||
		data->nodes_count != 1 || !data->nodes[0].has_visibility || !data->nodes[0].visibility.visible)
	{
		return false;
	}

	const cgltf_animation* animation = &data->animations[0];
	for (cgltf_size i = 0; i < sizeof(pointers) / sizeof(pointers[0]); ++i)
	{
		const cgltf_animation_channel* channel = &animation->channels[i];
		if (channel->target_path != cgltf_animation_path_type_pointer || channel->target_node ||
			!channel->target_pointer || strcmp(channel->target_pointer, pointers[i]) != 0 ||
			channel->sampler != &animation->samplers[i])
		{
			return false;
		}
	}

	const cgltf_animation_channel* channel = &animation->channels[5];
	if (channel->target_path != cgltf_animation_path_type_translation ||
		channel->target_node != &data->nodes[0] || channel->target_pointer ||
		channel->sampler != &animation->samplers[5])
	{
		return false;
	}

	bool used = false;
	bool visibility_used = false;
	bool is_required = false;
	for (cgltf_size i = 0; i < data->extensions_used_count; ++i)
	{
		used = used || strcmp(data->extensions_used[i], "KHR_animation_pointer") == 0;
		visibility_used = visibility_used || strcmp(data->extensions_used[i], "KHR_node_visibility") == 0;
	}
	for (cgltf_size i = 0; i < data->extensions_required_count; ++i)
	{
		is_required = is_required || strcmp(data->extensions_required[i], "KHR_animation_pointer") == 0;
	}

	return used && visibility_used && is_required == required &&
		animation->samplers[0].output->count == 4 &&
		animation->samplers[1].output->component_type == cgltf_component_type_r_8u &&
		animation->samplers[1].interpolation == cgltf_interpolation_type_step &&
		animation->samplers[4].interpolation == cgltf_interpolation_type_cubic_spline &&
		animation->samplers[4].output->count == 6;
}

static int test_animation_pointer()
{
	const char* json = R"({
		"asset": {"version":"2.0"},
		"extensionsUsed": [
			"KHR_animation_pointer",
			"KHR_node_visibility"
		],
		"extensionsRequired": ["KHR_animation_pointer"],
		"buffers": [{"byteLength":8,"uri":"data:application/octet-stream;base64,AAAAAAAAgD8="}],
		"bufferViews": [{"buffer":0,"byteLength":8}],
		"accessors": [
			{"bufferView":0,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},
			{"componentType":5126,"count":4,"type":"SCALAR"},
			{"componentType":5121,"count":2,"type":"SCALAR"},
			{"componentType":5126,"count":2,"type":"VEC4"},
			{"componentType":5126,"count":2,"type":"SCALAR"},
			{"componentType":5126,"count":6,"type":"VEC3"},
			{"componentType":5126,"count":2,"type":"VEC3"},
			{"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[0,0,0]},
			{"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[0,0,0]}
		],
		"materials": [{"pbrMetallicRoughness":{}}],
		"meshes": [{"primitives":[{"attributes":{"POSITION":7},"material":0,"targets":[{"POSITION":8},{"POSITION":8}]}]}],
		"nodes": [{"mesh":0,"extras":{"a/b~c\"":0},"extensions":{"KHR_node_visibility":{"visible":true}}}],
		"scenes": [{"nodes":[0]}],
		"scene": 0,
		"animations": [{"samplers":[{"input":0,"output":1},{"input":0,"output":2,"interpolation":"STEP"},{"input":0,"output":3},{"input":0,"output":4},{"input":0,"output":5,"interpolation":"CUBICSPLINE"},{"input":0,"output":6}],"channels":[{"sampler":0,"target":{"extensions":{"KHR_animation_pointer":{"pointer":"/nodes/0/weights"}},"path":"pointer"}},{"sampler":1,"target":{"path":"pointer","extensions":{"KHR_animation_pointer":{"pointer":"/nodes/0/extensions/KHR_node_visibility/visible"}}}},{"sampler":2,"target":{"path":"pointer","extensions":{"KHR_animation_pointer":{"pointer":"/materials/0/pbrMetallicRoughness/baseColorFactor"}}}},{"sampler":3,"target":{"path":"pointer","extensions":{"KHR_animation_pointer":{"pointer":"/nodes/0/extras/a~1b~0c\""}}}},{"sampler":4,"target":{"path":"pointer","extensions":{"KHR_animation_pointer":{"pointer":"/nodes/0/scale"}}}},{"sampler":5,"target":{"node":0,"path":"translation"}}]}]
	})";

	cgltf_options options = {};
	cgltf_data* data0 = NULL;
	cgltf_result result = cgltf_parse(&options, json, strlen(json), &data0);
	if (result != cgltf_result_success)
	{
		return result;
	}

	bool valid = check_animation_pointer(data0, true);
	if (valid)
	{
		cgltf_animation_channel* channel = &data0->animations[0].channels[0];
		char* pointer = channel->target_pointer;
		channel->target_pointer = NULL;
		valid = cgltf_validate(data0) == cgltf_result_invalid_gltf;
		channel->target_pointer = pointer;
		channel->target_node = &data0->nodes[0];
		valid = valid && cgltf_validate(data0) == cgltf_result_invalid_gltf;
		channel->target_node = NULL;
		channel->target_path = cgltf_animation_path_type_translation;
		valid = valid && cgltf_validate(data0) == cgltf_result_invalid_gltf;
		channel->target_path = cgltf_animation_path_type_pointer;
	}

	cgltf_size required_count = data0->extensions_required_count;
	for (int required = 1; required >= 0 && valid; --required)
	{
		data0->extensions_required_count = required ? required_count : 0;
		cgltf_size size = cgltf_write(&options, NULL, 0, data0);
		char* buffer = (char*)malloc(size);
		cgltf_data* data1 = NULL;
		valid = size > 0 && buffer &&
			cgltf_write(&options, buffer, size, data0) == size &&
			cgltf_parse(&options, buffer, size - 1, &data1) == cgltf_result_success &&
			check_animation_pointer(data1, required != 0);
		cgltf_free(data1);
		free(buffer);
	}
	data0->extensions_required_count = required_count;
	cgltf_free(data0);

	if (!valid)
	{
		fprintf(stderr, "Animation pointer mismatch.\n");
		return -1;
	}

	return cgltf_result_success;
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		int result = test_node_visibility();
		return result == cgltf_result_success ? test_animation_pointer() : result;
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
