// The stomp on landing: one shockwave. When you have landed says menu/features/people.throws.cpp.
void tickStomp() {
    if (vinco::people::tickStomp(g_stompLanding, GetTickCount64())) notify("Stomp: " + std::to_string(shockwave()) + " thrown");
}
