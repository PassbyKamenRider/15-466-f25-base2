#include "PlayMode.hpp"

#include "LitColorTextureProgram.hpp"

#include "DrawLines.hpp"
#include "Mesh.hpp"
#include "Load.hpp"
#include "gl_errors.hpp"
#include "data_path.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <random>

GLuint hexapod_meshes_for_lit_color_texture_program = 0;
Load< MeshBuffer > hexapod_meshes(LoadTagDefault, []() -> MeshBuffer const * {
	MeshBuffer const *ret = new MeshBuffer(data_path("test.pnct"));
	hexapod_meshes_for_lit_color_texture_program = ret->make_vao_for_program(lit_color_texture_program->program);
	return ret;
});

Load< Scene > hexapod_scene(LoadTagDefault, []() -> Scene const * {
	return new Scene(data_path("test.scene"), [&](Scene &scene, Scene::Transform *transform, std::string const &mesh_name){
		Mesh const &mesh = hexapod_meshes->lookup(mesh_name);

		scene.drawables.emplace_back(transform);
		Scene::Drawable &drawable = scene.drawables.back();

		drawable.pipeline = lit_color_texture_program_pipeline;

		drawable.pipeline.vao = hexapod_meshes_for_lit_color_texture_program;
		drawable.pipeline.type = mesh.type;
		drawable.pipeline.start = mesh.start;
		drawable.pipeline.count = mesh.count;
	});
});

void PlayMode::initialize_enemy() {
	for (auto &enemy_prefab : enemy_prefabs) {
		Enemy new_enemy;
		new_enemy.transform = enemy_prefab;
		if (enemy_prefab->name == "Enemy" || enemy_prefab->name == "Enemy.001") {
			// enemy that cannot be defeated, need to jump to avoid
			std::vector<SDL_Keycode> input_seq = {SDLK_ESCAPE, SDLK_ESCAPE, SDLK_ESCAPE, SDLK_ESCAPE, SDLK_ESCAPE};
			new_enemy.input_sequence = input_seq;
			new_enemy.type = 0;
		} else if (enemy_prefab->name == "Enemy.002" || enemy_prefab->name == "Enemy.003") {
			std::vector<SDL_Keycode> input_seq = {SDLK_UP, SDLK_RIGHT, SDLK_DOWN, SDLK_DOWN, SDLK_DOWN};
			new_enemy.input_sequence = input_seq;
			new_enemy.type = 1;
		} else if (enemy_prefab->name == "Enemy.004" || enemy_prefab->name == "Enemy.005") {
			std::vector<SDL_Keycode> input_seq = {SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN};
			new_enemy.input_sequence = input_seq;
			new_enemy.type = 1;
		}
		new_enemy.is_active = false;
		new_enemy.initial_position = enemy_prefab->position;
		enemies.push_back(new_enemy);
	}
}

void PlayMode::spawn_enemy() {
	std::vector<Enemy*> available_enemies;

    for (auto &enemy : enemies) {
        if (!enemy.is_active) {
            available_enemies.push_back(&enemy);
        }
    }

    if (available_enemies.empty()) {
        std::cout << "No available enemy to spawn!" << std::endl;
        return;
    }

	//randomly select an available enemy
    int idx = std::rand() % available_enemies.size();
    Enemy* chosen = available_enemies[idx];

    std::cout << "Spawning " << chosen->transform->name << std::endl;
	chosen->transform->position.x = player_transform->position.x;
    chosen->transform->position.y = player_transform->position.y - 40.0f;
    chosen->is_active = true;
}

PlayMode::PlayMode() : scene(*hexapod_scene) {
	//get pointers to leg for convenience:
	for (auto &transform : scene.transforms) {
		if (transform.name == "Player") player_transform = &transform;
		if (transform.name.rfind("Enemy", 0) == 0) enemy_prefabs.push_back(&transform);
		if (transform.name == "Leg_fl") leg_fl = &transform;
		if (transform.name == "Leg_fr") leg_fr = &transform;
		if (transform.name == "Leg_bl") leg_bl = &transform;
		if (transform.name == "Leg_br") leg_br = &transform;
	}

	//get pointer to camera for convenience:
	if (scene.cameras.size() != 1) throw std::runtime_error("Expecting scene to have exactly one camera, but it has " + std::to_string(scene.cameras.size()));
	camera = &scene.cameras.front();

	//load precreated enemies:
	initialize_enemy();
	std::cout << enemy_prefabs.size() << " enemies initialized." << std::endl;
}

PlayMode::~PlayMode() {
}

bool PlayMode::handle_event(SDL_Event const &evt, glm::uvec2 const &window_size) {
	if (player_health <= 0) return false;
	if (evt.type == SDL_EVENT_KEY_DOWN) {
		auto inputkey = evt.key.key;

		// player jump
		if (inputkey == SDLK_SPACE && is_on_ground) {
			if (player_transform && player_transform->position.z <= player_spawn_height + 0.001f) {
				vertical_velocity = jump_velocity;
				is_on_ground = false;
				jump_progress = 0.0f;
			}
			return true;
		}

		// keep track of player input sequence
		if (inputkey == SDLK_UP || inputkey == SDLK_DOWN || inputkey == SDLK_LEFT || inputkey == SDLK_RIGHT)
		{
			player_input_sequence.push_back(inputkey);
			if (player_input_sequence.size() > max_input_length)
				player_input_sequence.erase(player_input_sequence.begin());
		}

		// teleport enemy outside of view if input sequence is completed
		bool enemy_defeated = false;
		for (auto &enemy : enemies) {
			if (!enemy.is_active) continue;
			
			if (player_input_sequence == enemy.input_sequence) {
				std::cout << enemy.transform->name << " defeated!" << std::endl;
				enemy.is_active = false;
				enemy.transform->position = enemy.initial_position;
				enemy_defeated = true;
			}
		}
		if (enemy_defeated) player_input_sequence.clear();
	}

	return false;
}

void PlayMode::update(float elapsed) {
	if (player_health <= 0) return;

	//camera settings:
	camera->transform->position.y = 12.0f;
	camera->transform->position.z = -12.0f;

	//apply gravity:
	if (player_transform) {
		player_transform->position.z += vertical_velocity * elapsed;
		vertical_velocity += gravity * elapsed;

		if (player_transform->position.z > player_spawn_height) {
			player_transform->position.z = player_spawn_height;
			vertical_velocity = 0.0f;
			is_on_ground = true;
			leg_bl->rotation = glm::angleAxis(glm::radians(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
			leg_br->rotation = glm::angleAxis(glm::radians(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
			leg_fl->rotation = glm::angleAxis(glm::radians(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
			leg_fr->rotation = glm::angleAxis(glm::radians(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
		}
	}

	//jump animation:
	if (!is_on_ground)
	{
		float total_height = -(jump_velocity * jump_velocity) / (2.0f * gravity);
    	float current_height = player_transform->position.z + 2.5f; // since player spawns at z = -2.5
		jump_progress = glm::clamp(current_height / total_height, 0.0f, 1.0f);

		float angle = jump_progress * 70.0f;
		leg_br->rotation = glm::angleAxis(glm::radians(-angle), glm::vec3(0, 1, 0));
		leg_bl->rotation = glm::angleAxis(glm::radians(-angle), glm::vec3(0, 1, 0));
		leg_fr->rotation = glm::angleAxis(glm::radians(angle), glm::vec3(0, 1, 0));
		leg_fl->rotation = glm::angleAxis(glm::radians(angle), glm::vec3(0, 1, 0));
	}

	//spawn enemy
	enemy_spawn_timer += elapsed;

	if (enemy_spawn_timer >= enemy_spawn_interval) {
		spawn_enemy();
		enemy_spawn_timer = 0.0f;
	}

	//enemy movement:
	for (auto &enemy : enemies)
	{
		if (!enemy.is_active) continue;
		enemy.transform->position.y += 15.0f * elapsed;
		if (enemy.transform->position.y > 0.0f)
		{
			if (!is_on_ground && enemy.type == 0)
			{
				enemy.is_active = false;
				enemy.transform->position = enemy.initial_position;
				continue;
			}
			player_health -= 1;
			std::cout << "Enemy reached player!" << std::endl;
			std::cout << "Player health decreased to " << player_health << std::endl;
			if (player_health <= 0)
			{
				camera->transform->position.z = -100.0f; // move camera away for blank screen
				std::cout << "Game Over!" << std::endl;
			}
			enemy.is_active = false;
			enemy.transform->position = enemy.initial_position;
		}
		if (enemy.transform->position.y > 15.0f)
		{
			std::cout << "Enemy left!" << std::endl;
			enemy.is_active = false;
		}
	}

	//reset button press counters:
	left.downs = 0;
	right.downs = 0;
	up.downs = 0;
	down.downs = 0;
}

void PlayMode::draw(glm::uvec2 const &drawable_size) {
	//update camera aspect ratio for drawable:
	camera->aspect = float(drawable_size.x) / float(drawable_size.y);

	//set up light type and position for lit_color_texture_program:
	// TODO: consider using the Light(s) in the scene to do this
	glUseProgram(lit_color_texture_program->program);
	glUniform1i(lit_color_texture_program->LIGHT_TYPE_int, 1);
	glUniform3fv(lit_color_texture_program->LIGHT_DIRECTION_vec3, 1, glm::value_ptr(glm::vec3(0.0f, 0.0f,1.0f)));
	glUniform3fv(lit_color_texture_program->LIGHT_ENERGY_vec3, 1, glm::value_ptr(glm::vec3(1.0f, 1.0f, 0.95f)));
	glUseProgram(0);

	glClearColor(0.5f, 0.5f, 0.5f, 1.0f);
	glClearDepth(1.0f); //1.0 is actually the default value to clear the depth buffer to, but FYI you can change it.
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LESS); //this is the default depth comparison function, but FYI you can change it.

	GL_ERRORS(); //print any errors produced by this setup code

	scene.draw(*camera);

	glDisable(GL_DEPTH_TEST);
	float aspect = float(drawable_size.x) / float(drawable_size.y);
	DrawLines lines(glm::mat4(
		1.0f / aspect, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f
	));
	constexpr float H = 0.09f;
	float spacing = H * 1.2f;
	float start_x = -aspect + 0.1f;
	float y = 0.65f;

	//game over text, skip other UI elements
	if (player_health <= 0)
	{
		lines.draw_text("Game Over",
			glm::vec3(-4.0f * spacing / 2.0f, 0.0f, 0.0f),
			glm::vec3(H, 0.0f, 0.0f),
			glm::vec3(0.0f, H, 0.0f),
			glm::u8vec4(0xff, 0x00, 0x00, 0xff)
		);
		return;
	}

	{
		//player health display
		lines.draw_text("Health: " + std::to_string(player_health),
			glm::vec3(start_x, 0.8f, 0.0f),
			glm::vec3(H, 0.0f, 0.0f),
			glm::vec3(0.0f, H, 0.0f),
			glm::u8vec4(0x00, 0x00, 0x00, 0xff)
		);

		//player input sequence display
		for (size_t i = 0; i < player_input_sequence.size(); ++i) {
			std::string symbol;
			float x_scale = 1.0f;
			switch(player_input_sequence[i]) {
				case SDLK_UP: symbol = "/\\"; x_scale = 0.6f; break;
				case SDLK_DOWN: symbol = "\\/"; x_scale = 0.6f; break;
				case SDLK_LEFT: symbol = "<"; break;
				case SDLK_RIGHT: symbol = ">"; break;
				default: break;
			}

			lines.draw_text(symbol,
				glm::vec3(start_x + i * spacing, y, 0.0f),
				glm::vec3(H * x_scale, 0.0f, 0.0f),
				glm::vec3(0.0f, H, 0.0f),
				glm::u8vec4(0x00, 0x00, 0x00, 0xff)
			);
		}

		//tutorial text
		lines.draw_text("Lego: Jump!",
			glm::vec3(aspect-0.9f, 0.9f, 0.0f),
			glm::vec3(H, 0.0f, 0.0f),
			glm::vec3(0.0f, H, 0.0f),
			glm::u8vec4(0x00, 0x00, 0x00, 0xff)
		);

		lines.draw_text("Ball: /\\ > \\/ \\/ \\/",
			glm::vec3(aspect-0.9f, 0.9f - spacing, 0.0f),
			glm::vec3(H, 0.0f, 0.0f),
			glm::vec3(0.0f, H, 0.0f),
			glm::u8vec4(0x00, 0x00, 0x00, 0xff)
		);

		lines.draw_text("Box: \\/ < > /\\ \\/",
			glm::vec3(aspect-0.9f, 0.9f - 2*spacing, 0.0f),
			glm::vec3(H, 0.0f, 0.0f),
			glm::vec3(0.0f, H, 0.0f),
			glm::u8vec4(0x00, 0x00, 0x00, 0xff)
		);
	}
}
