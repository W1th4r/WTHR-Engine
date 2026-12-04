#include "PhysicsWorld.hpp"
#include <algorithm>
#include <cmath>


PhysicsWorld::PhysicsWorld() : m_Scene(nullptr)
{
}

PhysicsWorld::PhysicsWorld(Scene* scene) : m_Scene(scene)
{
}

void PhysicsWorld::SetScene(Scene* scene)
{
	m_Scene = scene;
}

PhysicsWorld::~PhysicsWorld()
{
}

void PhysicsWorld::stepSimulation(float fixedDeltaTime)
{
	if (!m_Scene)
		return;

	if (m_Scene->m_SceneState == State::Paused || m_Scene->m_SceneState == State::Edit)
		return;

	entt::registry& reg = m_Scene->GetRegistry();

	reg.view<RigidBody, Transform>().each([&](entt::entity entity, RigidBody& body, Transform& transform) {
		if (!body.isKinematic && body.useGravity)
		{
			body.velocity.y += gravity * fixedDeltaTime;
		}

		if (!body.isKinematic)
		{
			body.position += body.velocity * fixedDeltaTime;
		}

		if (body.position.y < -5.0f)
		{
			body.position.y = -5.0f;
			if (body.velocity.y < 0.0f)
			{
				body.velocity.y = 0.0f;
			}
		}

		if (body.isKinematic)
		{
			// body.position = yourManualMovementFunction(entity);
		}

		transform.position = body.position;
		});

	detectCollision(fixedDeltaTime);

	reg.view<Bullet, Transform>().each([&](entt::entity entity, Bullet& bullet, Transform& transform) {
		if (bullet.active)
		{
			bullet.position += bullet.velocity * fixedDeltaTime;
			transform.position = bullet.position;
		}
		});
}

RigidBody PhysicsWorld::createRigidBody(const RigidBodyDesc& desc)
{
	return RigidBody(desc);
}

void PhysicsWorld::destroyRigidBody(RigidBodyID id)
{
}

RigidBody* PhysicsWorld::getRigidBody(RigidBodyID id)
{
	return nullptr;
}

Collider PhysicsWorld::createCollider(const ColliderDesc& desc)
{
	return Collider(desc);
}

void PhysicsWorld::attachCollider(RigidBodyID body, ColliderID collider)
{
}

void PhysicsWorld::detachCollider(RigidBodyID body, ColliderID collider)
{
}

void PhysicsWorld::setCollisionCallback(CollisionCallback cb)
{
}

void PhysicsWorld::setTriggerCallback(TriggerCallback cb)
{
}

void PhysicsWorld::detectCollision(float fixedDeltaTime)
{
	if (!m_Scene)
		return;

	entt::registry& reg = m_Scene->GetRegistry();

	struct GridCell
	{
		std::vector<entt::entity> entities;
	};

	const float cellSize = 4.0f;
	std::unordered_map<uint64_t, GridCell> grid;

	auto cellKey = [](int x, int y, int z) -> uint64_t {
		uint64_t h1 = std::hash<int>{}(x);
		uint64_t h2 = std::hash<int>{}(y);
		uint64_t h3 = std::hash<int>{}(z);
		return h1 ^ (h2 * 0x9e3779b97f4a7c15ULL + (h1 << 6) + (h1 >> 2)) ^ (h3 << 2);
		};

	// Phase 1: Broad phase - build spatial grid with velocity/step padding
	auto view = reg.view<RigidBody, Collider, Transform>();
	view.each([&](entt::entity entity, RigidBody& body, Collider& col, Transform& trans) {
		glm::vec3 effectiveSize = glm::abs(col.size * trans.scale);
		glm::vec3 halfExtents = effectiveSize * 0.5f;

		glm::vec3 stepDelta = body.velocity * fixedDeltaTime;
		glm::vec3 pad = glm::abs(stepDelta) + glm::vec3(0.25f);

		glm::vec3 min = trans.position - halfExtents - pad;
		glm::vec3 max = trans.position + halfExtents + pad;

		int minX = static_cast<int>(std::floor(min.x / cellSize));
		int maxX = static_cast<int>(std::floor(max.x / cellSize));
		int minY = static_cast<int>(std::floor(min.y / cellSize));
		int maxY = static_cast<int>(std::floor(max.y / cellSize));
		int minZ = static_cast<int>(std::floor(min.z / cellSize));
		int maxZ = static_cast<int>(std::floor(max.z / cellSize));

		for (int x = minX; x <= maxX; ++x)
		{
			for (int y = minY; y <= maxY; ++y)
			{
				for (int z = minZ; z <= maxZ; ++z)
				{
					grid[cellKey(x, y, z)].entities.push_back(entity);
				}
			}
		}
		});

	std::unordered_set<uint64_t> processedPairs;

	// Phase 2: Narrow phase within each cell
	for (auto& [key, cell] : grid)
	{
		auto& entities = cell.entities;
		size_t count = entities.size();
		if (count < 2)
			continue;

		for (size_t i = 0; i < count; ++i)
		{
			entt::entity entityA = entities[i];

			for (size_t j = i + 1; j < count; ++j)
			{
				entt::entity entityB = entities[j];
				if (entityA == entityB)
					continue;

				entt::entity smaller = entityA < entityB ? entityA : entityB;
				entt::entity larger = entityA < entityB ? entityB : entityA;
				uint64_t pairId = (static_cast<uint64_t>(smaller) << 32) | static_cast<uint64_t>(larger);

				if (!processedPairs.insert(pairId).second)
					continue;

				auto& bodyA = reg.get<RigidBody>(entityA);
				auto& colA = reg.get<Collider>(entityA);
				auto& transA = reg.get<Transform>(entityA);

				auto& bodyB = reg.get<RigidBody>(entityB);
				auto& colB = reg.get<Collider>(entityB);
				auto& transB = reg.get<Transform>(entityB);

				glm::vec3 halfA = glm::abs(colA.size * transA.scale) * 0.5f;
				glm::vec3 halfB = glm::abs(colB.size * transB.scale) * 0.5f;

				glm::vec3 minA = transA.position - halfA;
				glm::vec3 maxA = transA.position + halfA;
				glm::vec3 minB = transB.position - halfB;
				glm::vec3 maxB = transB.position + halfB;

				if (maxA.x < minB.x || minA.x > maxB.x ||
					maxA.y < minB.y || minA.y > maxB.y ||
					maxA.z < minB.z || minA.z > maxB.z)
				{
					continue;
				}

				resolveCollision(bodyA, colA, transA, bodyB, colB, transB);
			}
		}
	}
}
void PhysicsWorld::resolveCollision(RigidBody& bodyA, Collider& colA, Transform& transA,
	RigidBody& bodyB, Collider& colB, Transform& transB)
{
	const float invMassA = (bodyA.isKinematic || bodyA.mass <= 0.0f) ? 0.0f : (1.0f / bodyA.mass);
	const float invMassB = (bodyB.isKinematic || bodyB.mass <= 0.0f) ? 0.0f : (1.0f / bodyB.mass);
	const float invMassSum = invMassA + invMassB;

	if (invMassSum <= 0.0f)
		return;

	glm::vec3 halfA = glm::abs(colA.size * transA.scale) * 0.5f;
	glm::vec3 halfB = glm::abs(colB.size * transB.scale) * 0.5f;

	glm::vec3 minA = transA.position - halfA;
	glm::vec3 maxA = transA.position + halfA;
	glm::vec3 minB = transB.position - halfB;
	glm::vec3 maxB = transB.position + halfB;

	float overlapX = std::min(maxA.x, maxB.x) - std::max(minA.x, minB.x);
	float overlapY = std::min(maxA.y, maxB.y) - std::max(minA.y, minB.y);
	float overlapZ = std::min(maxA.z, maxB.z) - std::max(minA.z, minB.z);

	if (overlapX < 0.0f || overlapY < 0.0f || overlapZ < 0.0f)
		return;

	// Tune restitution (0.0f = no bounce, 0.2f = slight bounce)
	const float restitution = 1.0f;

	// Choose axis of minimum penetration (slight bias toward Y for stacking/grounding)
	float pen = 0.0f;
	float sign = 1.0f;
	int axis = 0; // 0 = X, 1 = Y, 2 = Z

	if (overlapY <= overlapX * 1.05f && overlapY <= overlapZ * 1.05f)
	{
		axis = 1;
		pen = overlapY;
		sign = (transA.position.y >= transB.position.y) ? 1.0f : -1.0f;
	}
	else if (overlapX <= overlapZ)
	{
		axis = 0;
		pen = overlapX;
		sign = (transA.position.x >= transB.position.x) ? 1.0f : -1.0f;
	}
	else
	{
		axis = 2;
		pen = overlapZ;
		sign = (transA.position.z >= transB.position.z) ? 1.0f : -1.0f;
	}

	// Normal points along +axis * sign (from B toward A when sign > 0)
	glm::vec3 n(0.0f);
	n[axis] = sign;

	// 1. Positional depenetration weighted by inverse mass
	float ratioA = invMassA / invMassSum;
	float ratioB = invMassB / invMassSum;

	bodyA.position[axis] += sign * pen * ratioA;
	bodyB.position[axis] -= sign * pen * ratioB;

	// 2. Action-reaction velocity impulse along normal n
	glm::vec3 relVel = bodyA.velocity - bodyB.velocity;
	float velAlongNormal = glm::dot(relVel, n);

	// Only apply impulse if bodies are moving toward each other along n
	if (velAlongNormal < 0.0f)
	{
		float j = -(1.0f + restitution) * velAlongNormal / invMassSum;
		glm::vec3 impulse = j * n;

		bodyA.velocity += impulse * invMassA;
		bodyB.velocity -= impulse * invMassB;
	}

	// Sync transforms
	transA.position = bodyA.position;
	transB.position = bodyB.position;
}