// Integration checks against the game classes; no X display or replacement logic.
#include "actual.h"
#include <cstring>

int main() {
  srandom(15061996);
  World *world = new World(False);
  world->reset();
  Locator *locator = new Locator(world);
  char name[] = "Archeology";
  Human *human = new Human(world, locator, name, 3, 0);
  locator->register_human(human);
  Ninja *ninja = new Ninja(world, locator, world->empty_rect(Ninja::get_size_max()));
  locator->add(ninja);
  ninja->set_intel(human);
  Doppel *doppel = new Doppel(world, locator, world->empty_rect(Doppel::get_size_max()));
  MGun *gun = new MGun(world, locator, world->empty_rect(MGun::get_size_max()));
  MedKit *kit = new MedKit(world, locator, world->empty_rect(MedKit::get_size_max()));
  locator->add(doppel); locator->add(gun); locator->add(kit);
  locator->clock(); // Commit pending objects.
  ninja->collide(doppel); ninja->collide(gun); ninja->collide(kit);
  assert(ninja->get_items_num() == 2);
  assert(ninja->get_item_current() == doppel);
  assert(ninja->get_weapons_num() == 1);
  ninja->set_health_next(37);
  locator->clock();
  assert(ninja->get_health() == 37);
  human->set_command(IT_ITEM_USE);
  locator->clock(); // Human::clock -> Ninja::act -> User::_act -> Doppel::use.
  Physical *clone = NULL;
  PhysicalIter iter(*locator);
  while (Physical *p = iter())
    if (p != ninja && p->get_class_id() == A_Ninja) clone = p;
  assert(clone);
  assert(clone->get_health() == 100);
  assert(clone->get_items_num() == 0 && clone->get_weapons_num() == 0);
  assert(clone->get_dont_collide() == ninja);
  Intel *slave = clone->get_intel();
  assert(slave && !slave->is_human() && !slave->is_enemy());
  assert(std::strcmp(slave->get_name(), "Slave") == 0);
  assert(((Machine *)slave)->get_master_intel_id() == human->get_intel_id());
  assert(locator->neutrals_alive() == 1);
  Id cloneId = clone->get_id();
  locator->clock();
  assert(ninja->get_items_num() == 1); // Consumed Doppel removed from inventory.
  cout << "PASS inventory -> Human command -> Doppel::use -> fresh Ninja + Neutral/master" << endl;
  for (int turn = 0; turn < 250; ++turn) {
    human->set_command(turn % 30 < 15 ? IT_UP_R : IT_UP_L);
    world->clock(); locator->clock();
    assert(locator->lookup(cloneId));
  }
  cout << "PASS 250 turns of Ninja movement, shared Machine AI, collision/update lifecycle" << endl;
  clone->kill_self();
  locator->clock();
  assert(!slave->alive());
  for (int turn = 0; turn < 150; ++turn) locator->clock();
  assert(!locator->lookup(cloneId));
  cout << "PASS clone death -> Intel::die -> corpse expiry -> Locator deletion" << endl;
  locator->reset();
  cout << "PASS Locator reset" << endl;
  return 0;
}
