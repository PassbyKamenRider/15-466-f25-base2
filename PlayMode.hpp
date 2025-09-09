#include "Mode.hpp"

#include "Scene.hpp"

#include <glm/glm.hpp>

#include <vector>
#include <deque>

struct PlayMode : Mode {
	PlayMode();
	virtual ~PlayMode();

	//functions called by main loop:
	virtual bool handle_event(SDL_Event const &, glm::uvec2 const &window_size) override;
	virtual void update(float elapsed) override;
	virtual void draw(glm::uvec2 const &drawable_size) override;

	//----- game state -----

	//input tracking:
	struct Button {
		uint8_t downs = 0;
		uint8_t pressed = 0;
	} left, right, down, up;

	//local copy of the game scene (so code can change it during gameplay):
	Scene scene;
	
	//camera:
	Scene::Camera *camera = nullptr;

	//player input:
	std::vector<SDL_Keycode> player_input_sequence;
	const int max_input_length = 5;

	//jump variables:
	float jump_velocity = -6.0f;
	float vertical_velocity = 0.0f;
	const float gravity = 9.8f;
	float jump_progress = 0.0f;
	bool is_on_ground = true;

	//player prefab:
	Scene::Transform *player_transform = nullptr;
	int player_health = 5;
	//player parts:
	Scene::Transform *leg_fl = nullptr;
	Scene::Transform *leg_fr = nullptr;
	Scene::Transform *leg_bl = nullptr;
	Scene::Transform *leg_br = nullptr;

	//enemy prefabs:
	float player_spawn_height = -2.5f;
	std::vector<Scene::Transform*> enemy_prefabs;

	//enemy struct:
	struct Enemy {
		Scene::Transform *transform;
		glm::vec3 initial_position;
		std::vector<SDL_Keycode> input_sequence;
		bool is_active = false;
		int type;
	};

	//enemy list:
	std::vector<Enemy> enemies;

	//enemy spawner:
	//precreated the enemies for simplicity:
	void initialize_enemy();
	//teleport the precreated enemy to the spawn location:
	void spawn_enemy();
	//enemy spawner timer:
	float enemy_spawn_timer = 0.0f;
	const float enemy_spawn_interval = 2.0f;
};
