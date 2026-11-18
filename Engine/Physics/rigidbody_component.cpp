#include "pch.h"

#include "rigidbody_component.h"

#include "collider.h"
#include "physics.h"
#include "game_object.h"
#include "gui.h"
#include "Components/transform.h"

namespace engine
{
void RigidbodyComponent::ConstructRigidbody()
{
    m_transform_ = GameObject()->Transform();

    if (m_bt_motion_state_ == nullptr)
    {
        const auto transform = GameObject()->Transform();
        const auto pos = transform->Position();
        const auto rot = transform->Rotation();

        auto starting_transform = btTransform();
        starting_transform.setIdentity();
        starting_transform.setOrigin(btVector3{pos.x, pos.y, pos.z});
        starting_transform.setRotation(btQuaternion(rot.x, rot.y, rot.z, rot.w));

        m_bt_motion_state_ = std::make_unique<btDefaultMotionState>(starting_transform);
    }

    if (m_rigidbody_shape_ == nullptr)
    {
        const auto transform = Transform();
        m_rigidbody_shape_ = std::make_unique<CompoundShape>(CompoundShape{transform});
    }

    if (m_ghost_shape_ == nullptr)
    {
        const auto transform = Transform();
        m_ghost_shape_ = std::make_unique<CompoundShape>(CompoundShape{transform});
    }

    if (m_bt_rigidbody_ == nullptr)
    {
        auto ctor_info = btRigidBody::btRigidBodyConstructionInfo(
            IsKinematicOrStatic() ? 0 : m_mass_,
            m_bt_motion_state_.get(),
            m_rigidbody_shape_->GetShape()
        );
        m_bt_rigidbody_ = std::make_unique<btRigidBody>(ctor_info);
        m_bt_rigidbody_->setUserPointer(this);
        m_is_registered_ = false;

        WriteRigidbody();
    }

    if (m_bt_ghost_object_ == nullptr)
    {
        m_bt_ghost_object_ = std::make_unique<btPairCachingGhostObject>();
        m_bt_ghost_object_->setCollisionShape(m_ghost_shape_->GetShape());
        m_bt_ghost_object_->setWorldTransform(m_bt_rigidbody_->getWorldTransform());
        m_bt_ghost_object_->setUserPointer(this);
        m_bt_ghost_object_->setCollisionFlags(
            m_bt_ghost_object_->getCollisionFlags() | btCollisionObject::CF_NO_CONTACT_RESPONSE
        );
    }
}

void RigidbodyComponent::RegisterToPhysics()
{
    if (m_is_registered_)
    {
        UnregisterFromPhysics();
    }

    ConstructRigidbody();
    Physics::AddRigidbody(shared_from_base<RigidbodyComponent>());
    m_is_registered_ = true;
}

void RigidbodyComponent::ReadRigidbody()
{
    ReadTransform();

    const auto bt_vel = m_bt_rigidbody_->getLinearVelocity();
    const auto bt_ang_vel = m_bt_rigidbody_->getAngularVelocity();

    m_velocity_ = Vector3{bt_vel.x(), bt_vel.y(), bt_vel.z()};
    m_angular_velocity_ = Vector3{bt_ang_vel.x(), bt_ang_vel.y(), bt_ang_vel.z()};
}

void RigidbodyComponent::WriteRigidbody()
{
    UpdateCompoundShape();
    WriteTransform();

    m_bt_rigidbody_->setLinearVelocity({m_velocity_.x, m_velocity_.y, m_velocity_.z});
    m_bt_rigidbody_->setAngularVelocity({m_angular_velocity_.x, m_angular_velocity_.y, m_angular_velocity_.z});
    m_bt_rigidbody_->setFriction(m_friction_);
    m_bt_rigidbody_->setRollingFriction(m_rolling_friction_);
    m_bt_rigidbody_->setSpinningFriction(m_spinning_friction_);
    m_bt_rigidbody_->setRestitution(m_bounciness_);
    m_bt_rigidbody_->setDamping(m_linear_damping_, m_angular_damping_);
    m_bt_rigidbody_->setCcdMotionThreshold(m_ccd_motion_threshold_);
    m_bt_rigidbody_->setCcdSweptSphereRadius(m_ccd_swept_sphere_radius_);

    const auto transform = GameObject()->Transform();
    const auto rot = transform->Rotation();
    const auto center_of_mass = Vector3::Transform(m_center_of_mass_, transform->LocalToWorld());
    auto bt_center_of_mass = btTransform::getIdentity();
    bt_center_of_mass.setOrigin({center_of_mass.x, center_of_mass.y, center_of_mass.z});
    bt_center_of_mass.setRotation({rot.x, rot.y, rot.z, rot.w});

    m_bt_rigidbody_->setCenterOfMassTransform(bt_center_of_mass);

    int flags = btRigidBody::CF_DYNAMIC_OBJECT;
    if (m_is_static_)
    {
        flags |= btRigidBody::CF_STATIC_OBJECT;
    }

    if (m_is_kinematic_)
    {
        flags |= btRigidBody::CF_KINEMATIC_OBJECT;
    }

    m_bt_rigidbody_->setFlags(IsKinematicOrStatic() ? BT_DISABLE_WORLD_GRAVITY : 0);
    m_bt_rigidbody_->setCollisionFlags(flags);
    m_bt_rigidbody_->setActivationState(
        !m_is_kinematic_ && !m_is_static_
        ? ACTIVE_TAG
        : m_is_kinematic_
        ? DISABLE_DEACTIVATION
        : ISLAND_SLEEPING
    );
    m_bt_rigidbody_->activate();

    // Update inertia
    {
        btVector3 inertia;
        m_rigidbody_shape_->GetShape()->calculateLocalInertia(m_mass_, inertia);
        m_bt_rigidbody_->setMassProps(IsKinematicOrStatic() ? 0 : m_mass_, inertia);
    }

    // Lock axis
    {
        btVector3 angular_factor = {1, 1, 1};
        btVector3 angular_velocity = m_bt_rigidbody_->getAngularVelocity();

        if (m_lock_axis_ & kAxisX)
        {
            angular_factor.setX(0);
            angular_velocity.setX(0);
        }

        if (m_lock_axis_ & kAxisY)
        {
            angular_factor.setY(0);
            angular_velocity.setY(0);
        }

        if (m_lock_axis_ & kAxisZ)
        {
            angular_factor.setZ(0);
            angular_velocity.setZ(0);
        }

        m_bt_rigidbody_->setAngularFactor(angular_factor);

        if (m_lock_axis_ != 0)
        {
            m_bt_rigidbody_->setAngularVelocity(angular_velocity);
        }
    }

    m_use_gravity_ ? m_bt_rigidbody_->clearGravity() : m_bt_rigidbody_->setGravity(btVector3(0, 0, 0));

    m_should_write_ = false;
}

void RigidbodyComponent::ReadTransform()
{
    btTransform bt_transform = m_bt_rigidbody_->getWorldTransform();

    const auto pos = bt_transform.getOrigin();
    const auto rot = bt_transform.getRotation();
    const auto transform = Transform();
    transform->SetPositionAndRotation({pos.x(), pos.y(), pos.z()}, {rot.x(), rot.y(), rot.z(), rot.w()});
    m_last_world_matrix_ = transform->WorldMatrix();
}

void RigidbodyComponent::WriteTransform()
{
    const auto transform = GameObject()->Transform();
    const auto pos = transform->Position();
    const auto rot = transform->Rotation();

    btTransform bt_transform = btTransform::getIdentity();
    bt_transform.setOrigin({pos.x, pos.y, pos.z});
    bt_transform.setRotation({rot.x, rot.y, rot.z, rot.w});

    m_bt_rigidbody_->setWorldTransform(bt_transform);
    m_last_world_matrix_ = Transform()->WorldMatrix();
}

void RigidbodyComponent::UnregisterFromPhysics()
{
    Physics::RemoveRigidbody(shared_from_base<RigidbodyComponent>());
    m_is_registered_ = false;
}

void RigidbodyComponent::UpdateCompoundShape() const
{
    m_rigidbody_shape_->UpdateShape();
    m_ghost_shape_->UpdateShape();
}

void RigidbodyComponent::UpdatePhysics()
{
    if (m_is_registered_)
    {
        UnregisterFromPhysics();
        WriteRigidbody();
        RegisterToPhysics();
    }
}

void RigidbodyComponent::OnPrePhysicsUpdate()
{
    if (Transform()->WorldMatrix() != m_last_world_matrix_)
    {
        WriteTransform();
    }

    m_bt_ghost_object_->setWorldTransform(m_bt_rigidbody_->getWorldTransform());

    if (m_should_write_)
    {
        WriteRigidbody();
    }
}

void RigidbodyComponent::OnPostPhysicsUpdate()
{
    ReadRigidbody();
}

void RigidbodyComponent::CollectOverlaps() const
{
    // process trigger collisions
    const auto this_go = GameObject();
    for (int i = 0; i < m_bt_ghost_object_->getNumOverlappingObjects(); i++)
    {
        const auto other = m_bt_ghost_object_->getOverlappingObject(i);
        const auto other_rb = static_cast<RigidbodyComponent *>(other->getUserPointer());
        if (other_rb == this)
        {
            continue;
        }

        if (other_rb == nullptr)
        {
            Logger::Warn("Unknown CollisionObject has been collided with %s", GameObject()->Name().c_str());
            continue;
        }

        Physics::AddTriggerOverlap(this_go, other_rb->GameObject());
    }
}

void RigidbodyComponent::AddCollider(const std::shared_ptr<Collider> &collider) const
{
    (collider->IsTrigger() ? m_ghost_shape_ : m_rigidbody_shape_)->AddChild(collider);
}

void RigidbodyComponent::RemoveCollider(const std::shared_ptr<Collider> &collider) const
{
    m_ghost_shape_->RemoveChild(collider);
    m_rigidbody_shape_->RemoveChild(collider);
}

void RigidbodyComponent::OnEnabled()
{
    RegisterToPhysics();
}

void RigidbodyComponent::OnUpdate()
{
    
}

void RigidbodyComponent::OnDisabled()
{
    UnregisterFromPhysics();
}

void RigidbodyComponent::OnDestroy()
{
    UnregisterFromPhysics();
}

void RigidbodyComponent::OnInspectorGui()
{
    if (Gui::BoolField("Is Static", m_is_static_))
    {
        SetStatic(m_is_static_);
    }

    if (Gui::BoolField("Is Kinematic", m_is_kinematic_))
    {
        SetKinematic(m_is_kinematic_);
    }

    if (Gui::BoolField("Use Gravity", m_use_gravity_))
    {
        SetGravity(m_use_gravity_);
    }

    if (Gui::FloatField("Mass", m_mass_))
    {
        SetMass(m_mass_);
    }

    if (Gui::Vector3Field("Center of Mass", m_center_of_mass_))
    {
        SetCenterOfMass(m_center_of_mass_);
    }

    if (Gui::Vector3Field("Velocity", m_velocity_))
    {
        SetVelocity(m_velocity_);
    }

    if (Gui::Vector3Field("Angular Velocity", m_angular_velocity_))
    {
        SetAngularVelocity(m_angular_velocity_);
    }

    if (ImGui::TreeNodeEx("Advanced Settings", ImGuiTreeNodeFlags_Framed))
    {
        if (Gui::FloatField("Friction", m_friction_))
        {
            SetFriction(m_friction_);
        }

        if (Gui::FloatField("Rolling Friction", m_rolling_friction_))
        {
            SetRollingFriction(m_rolling_friction_);
        }

        if (Gui::FloatField("Spinning Friction", m_spinning_friction_))
        {
            SetSpinningFriction(m_spinning_friction_);
        }

        if (Gui::FloatField("Bounciness", m_bounciness_))
        {
            SetBounciness(m_bounciness_);
        }

        if (Gui::FloatField("Linear Damping", m_linear_damping_))
        {
            SetLinearDamping(m_linear_damping_);
        }

        if (Gui::FloatField("Angular Damping", m_angular_damping_))
        {
            SetAngularDamping(m_angular_damping_);
        }

        if (ImGui::TreeNodeEx("Axis Lock"))
        {
            int lock_axis = m_lock_axis_;
            bool has_changes = false;
            has_changes |= ImGui::CheckboxFlags("X", &lock_axis, kAxisX);
            has_changes |= ImGui::CheckboxFlags("Y", &lock_axis, kAxisY);
            has_changes |= ImGui::CheckboxFlags("Z", &lock_axis, kAxisZ);
            has_changes |= ImGui::CheckboxFlags("All", &lock_axis, kAxisAll);

            if (has_changes)
            {
                SetLockAxis(static_cast<kLockAxis>(lock_axis));
            }

            ImGui::TreePop();
        }

        ImGui::TreePop();
    }

    if (ImGui::TreeNodeEx("Debug Info", ImGuiTreeNodeFlags_Framed))
    {
        if (ImGui::Button("WakeUp"))
        {
            WakeUp();
        }

        if (ImGui::TreeNodeEx("Compound Shape", ImGuiTreeNodeFlags_Framed))
        {
            if (ImGui::TreeNodeEx("Rigidbody Shape", ImGuiTreeNodeFlags_Framed))
            {
                m_rigidbody_shape_->OnInspectorGui();
                ImGui::TreePop();
            }

            if (ImGui::TreeNodeEx("Ghost Shape", ImGuiTreeNodeFlags_Framed))
            {
                m_ghost_shape_->OnInspectorGui();
                ImGui::TreePop();
            }

            ImGui::TreePop();
        }

        if (m_bt_rigidbody_ != nullptr && ImGui::TreeNodeEx("Physics Data", ImGuiTreeNodeFlags_Framed))
        {
            ImGui::BulletText("Is Sleeping : %d", IsSleeping());
            if (ImGui::TreeNodeEx("Rigidbody"))
            {
                btTransform bt_transform;
                m_bt_motion_state_->getWorldTransform(bt_transform);
                const auto origin = bt_transform.getOrigin();
                const auto rot = bt_transform.getRotation();
                const auto vel = m_bt_rigidbody_->getLinearVelocity();
                const auto ang_vel = m_bt_rigidbody_->getAngularVelocity();
                const auto total_force = m_bt_rigidbody_->getTotalForce();
                const auto total_torque = m_bt_rigidbody_->getTotalTorque();
                const auto com = m_bt_rigidbody_->getCenterOfMassPosition();
                const auto gravity = m_bt_rigidbody_->getGravity();
                const auto inertia = m_bt_rigidbody_->getLocalInertia();
                const auto ang_factor = m_bt_rigidbody_->getAngularFactor();

                ImGui::BulletText("Position       : {%.2f, %.2f, %.2f}", origin.x(), origin.y(), origin.z());
                ImGui::BulletText("Rotation       : {%.2f, %.2f, %.2f, %.2f}", rot.x(), rot.y(), rot.z(), rot.w());
                ImGui::BulletText("Velocity       : {%.2f, %.2f, %.2f}", vel.x(), vel.y(), vel.z());
                ImGui::BulletText("Ang Velocity   : {%.2f, %.2f, %.2f}", ang_vel.x(), ang_vel.y(), ang_vel.z());
                ImGui::BulletText("Total Force    : {%.2f, %.2f, %.2f}", total_force.x(), total_force.y(), total_force.z());
                ImGui::BulletText("Total Torque   : {%.2f, %.2f, %.2f}", total_torque.x(), total_torque.y(), total_torque.z());
                ImGui::BulletText("Ang Factor     : {%.2f, %.2f, %.2f}", ang_factor.x(), ang_factor.y(), ang_factor.z());
                ImGui::BulletText("Inertia        : {%.2f, %.2f, %.2f}", inertia.x(), inertia.y(), inertia.z());
                ImGui::BulletText("Center of Mass : {%.2f, %.2f, %.2f}", com.x(), com.y(), com.z());
                ImGui::BulletText("Gravity        : {%.2f, %.2f, %.2f}", gravity.x(), gravity.y(), gravity.z());
                ImGui::BulletText("Lock Axis      : %d", m_lock_axis_);
                ImGui::BulletText("Mass           : %.2f", m_bt_rigidbody_->getMass());
                ImGui::BulletText("Friction       : %.2f", m_bt_rigidbody_->getFriction());
                ImGui::BulletText("Rolling Friction       : %.2f", m_bt_rigidbody_->getRollingFriction());
                ImGui::BulletText("Spinning Friction      : %.2f", m_bt_rigidbody_->getSpinningFriction());
                ImGui::BulletText("Restitution(Bounciness): %.2f", m_bt_rigidbody_->getRestitution());
                ImGui::BulletText("Ang Damping            : %.2f", m_bt_rigidbody_->getAngularDamping());
                ImGui::BulletText("Lin Damping            : %.2f", m_bt_rigidbody_->getLinearDamping());
                ImGui::BulletText("Flags                  : %d", m_bt_rigidbody_->getFlags());
                ImGui::BulletText("Collision Flags        : %d", m_bt_rigidbody_->getCollisionFlags());
                ImGui::BulletText("Is In World            : %d", m_bt_rigidbody_->isInWorld());
                ImGui::BulletText("Deactivation Time      : %f", m_bt_rigidbody_->getDeactivationTime());
                ImGui::BulletText("Is Static Or Kinematic : %d", m_bt_rigidbody_->isStaticOrKinematicObject());
                ImGui::BulletText("Activation State       : %d", m_bt_rigidbody_->getActivationState());
                ImGui::TreePop();
            }

            const auto shape = m_bt_rigidbody_->getCollisionShape();

            if (ImGui::TreeNodeEx("Shape"))
            {
                ImGui::BulletText("Is Compound  : %d", shape->isCompound());
                ImGui::BulletText("Is Non-Moving: %d", shape->isNonMoving());
                ImGui::BulletText("Is Concave   : %d", shape->isConcave());
                ImGui::BulletText("Is Convex    : %d", shape->isConvex());
                ImGui::BulletText("Is Infinite  : %d", shape->isInfinite());
                ImGui::TreePop();
            }
            ImGui::TreePop();
        }

        ImGui::TreePop();
    }
}

std::shared_ptr<Transform> RigidbodyComponent::Transform()
{
    auto lock = m_transform_.lock();
    if (lock == nullptr)
    {
        lock = GameObject()->Transform();
        m_transform_ = lock;
    }

    return lock;
}

Vector3 RigidbodyComponent::Velocity() const
{
    return m_velocity_;
}

Vector3 RigidbodyComponent::AngularVelocity() const
{
    return m_angular_velocity_;
}

Vector3 RigidbodyComponent::CenterOfMass() const
{
    return m_center_of_mass_;
}

float RigidbodyComponent::Mass() const
{
    return m_mass_;
}

float RigidbodyComponent::Friction() const
{
    return m_friction_;
}

float RigidbodyComponent::RollingFriction() const
{
    return m_rolling_friction_;
}

float RigidbodyComponent::SpinningFriction() const
{
    return m_spinning_friction_;
}

float RigidbodyComponent::Bounciness() const
{
    return m_bounciness_;
}

float RigidbodyComponent::LinearDamping() const
{
    return m_linear_damping_;
}

float RigidbodyComponent::AngularDamping() const
{
    return m_angular_damping_;
}

bool RigidbodyComponent::IsSleeping() const
{
    return m_bt_rigidbody_ == nullptr || m_bt_rigidbody_->wantsSleeping();
}

bool RigidbodyComponent::IsKinematic() const
{
    return m_is_kinematic_;
}

bool RigidbodyComponent::IsStatic() const
{
    return m_is_static_;
}

bool RigidbodyComponent::UseGravity() const
{
    return m_use_gravity_;
}

kLockAxis RigidbodyComponent::LockAxis() const
{
    return m_lock_axis_;
}

bool RigidbodyComponent::IsKinematicOrStatic() const
{
    return IsKinematic() || IsStatic();
}

bool RigidbodyComponent::IsDynamic() const
{
    return !IsKinematicOrStatic();
}

void RigidbodyComponent::SetPosition(const Vector3 &position)
{
    Transform()->SetPosition(position);
}

void RigidbodyComponent::SetRotation(const Quaternion &rotation)
{
    Transform()->SetRotation(rotation);
}

void RigidbodyComponent::SetVelocity(const Vector3 &velocity)
{
    m_velocity_ = velocity;
    m_should_write_ = true;
}

void RigidbodyComponent::SetAngularVelocity(const Vector3 &angular_velocity)
{
    m_angular_velocity_ = angular_velocity;
    m_should_write_ = true;
}

void RigidbodyComponent::SetCenterOfMass(const Vector3 &center_of_mass)
{
    m_center_of_mass_ = center_of_mass;
    m_should_write_ = true;
}

void RigidbodyComponent::SetMass(const float mass)
{
    m_mass_ = mass;
    m_should_write_ = true;
}

void RigidbodyComponent::SetFriction(const float friction)
{
    m_friction_ = friction;
    m_should_write_ = true;
}

void RigidbodyComponent::SetRollingFriction(const float rolling_friction)
{
    m_rolling_friction_ = rolling_friction;
    m_should_write_ = true;
}

void RigidbodyComponent::SetSpinningFriction(const float spinning_friction)
{
    m_spinning_friction_ = spinning_friction;
    m_should_write_ = true;
}

void RigidbodyComponent::SetBounciness(const float bounciness)
{
    m_bounciness_ = bounciness;
    m_should_write_ = true;
}

void RigidbodyComponent::SetLinearDamping(const float linear_damping)
{
    m_linear_damping_ = linear_damping;
    m_should_write_ = true;
}

void RigidbodyComponent::SetAngularDamping(const float angular_damping)
{
    m_angular_damping_ = angular_damping;
    m_should_write_ = true;
}

void RigidbodyComponent::SetKinematic(const bool next_kinematic)
{
    m_is_kinematic_ = next_kinematic;
    m_should_write_ = true;
    UpdatePhysics();
}

void RigidbodyComponent::SetStatic(const bool next_static)
{
    m_is_static_ = next_static;
    m_should_write_ = true;
    UpdatePhysics();
}

void RigidbodyComponent::SetGravity(const bool use_gravity)
{
    m_use_gravity_ = use_gravity;
    m_should_write_ = true;
}

void RigidbodyComponent::SetLockAxis(kLockAxis axis)
{
    m_lock_axis_ = axis;
    m_should_write_ = true;
}

void RigidbodyComponent::SetContinuousCollision(const float motion_threshold, const float swept_sphere_radius)
{
    m_ccd_motion_threshold_ = motion_threshold;
    m_ccd_swept_sphere_radius_ = swept_sphere_radius;
    m_should_write_ = true;
}

void RigidbodyComponent::AddForce(const Vector3 &force, const kForceMode mode)
{
    switch (mode)
    {
        case kForceMode::kForce: // NOLINT(bugprone-branch-clone)
            m_bt_rigidbody_->applyCentralForce({force.x, force.y, force.z});
            break;
        case kForceMode::kImpulse:
            m_bt_rigidbody_->applyCentralImpulse({force.x, force.y, force.z});
            break;
    }

    ReadRigidbody();
    WakeUp();
}

void RigidbodyComponent::AddForceAtPosition(const Vector3 &force, const Vector3 &world_position, const kForceMode mode)
{
    auto rel = Vector3::Transform(world_position, m_transform_.lock()->WorldToLocal());
    switch (mode)
    {
        case kForceMode::kForce: // NOLINT(bugprone-branch-clone)
            m_bt_rigidbody_->applyForce({force.x, force.y, force.z}, {rel.x, rel.y, rel.z});
            break;
        case kForceMode::kImpulse:
            m_bt_rigidbody_->applyImpulse({force.x, force.y, force.z}, {rel.x, rel.y, rel.z});
            break;
    }

    ReadRigidbody();
    WakeUp();
}

void RigidbodyComponent::AddTorque(const Vector3 &torque, const kForceMode mode)
{
    switch (mode)
    {
        case kForceMode::kForce: // NOLINT(bugprone-branch-clone)
            m_bt_rigidbody_->applyTorque({torque.x, torque.y, torque.z});
            break;
        case kForceMode::kImpulse:
            m_bt_rigidbody_->applyTorqueImpulse({torque.x, torque.y, torque.z});
            break;
    }

    ReadRigidbody();
    WakeUp();
}

void RigidbodyComponent::ClearForces() const
{
    m_bt_rigidbody_->clearForces();
    WakeUp();
}

void RigidbodyComponent::MakeDynamic()
{
    SetKinematic(false);
    SetStatic(false);
}

void RigidbodyComponent::WakeUp() const
{
    m_bt_rigidbody_->activate(true);
}
}

CEREAL_REGISTER_TYPE(engine::RigidbodyComponent)