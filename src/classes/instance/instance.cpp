#include "instance.h"
#include <format>

std::string rbx::instance::get_name() {
	if (!this->addr) return "???";
	auto name_ptr = read<uintptr_t>(this->addr + Offsets::Instance::Name);
	if (!name_ptr) return "???";
	return read_string(name_ptr);
}

std::string rbx::instance::get_class_name() {
	if (!this->addr) return "???";
	auto c1 = read<uintptr_t>(this->addr + Offsets::Instance::ClassDescriptor);
	if (!c1) return "???_class1";
	auto c2 = read<uintptr_t>(c1 + Offsets::Instance::ClassName);
	if (!c2) return "???_class2";
	return read_string(c2);
}

std::vector<rbx::instance> rbx::instance::get_children() {
	std::vector<instance> children;
	if (!this->addr) return children;
	auto start = read<uintptr_t>(this->addr + Offsets::Instance::ChildrenStart);
	if (!start) return children;
	auto end = read<uintptr_t>(start + Offsets::Instance::ChildrenEnd);
	if (!end) return children;
	for (auto child = read<uintptr_t>(start); child < end; child += 0x10) {
		if (!child) continue;
		children.emplace_back(read<instance>(child));
	}
	return children;
}

rbx::instance rbx::instance::find_first_child(std::string name) {
	auto children = this->get_children();
	for (auto& child : children) if (child.get_name() == name) return child;
	return instance();
}

rbx::instance rbx::instance::find_first_child_of_class(std::string name) {
	auto children = this->get_children();
	for (auto& child : children) if (child.get_class_name() == name) return child;
	return instance();
}

void descendant_helper(std::vector<rbx::instance>& output, rbx::instance& current) {
	auto children = current.get_children();
	for (auto& child : children) {
		output.emplace_back(child);
		descendant_helper(output, child);
	}
}

std::vector<rbx::instance> rbx::instance::get_descendants() {
	std::vector<instance> descendants;
	descendant_helper(descendants, *this);
	return descendants;
}

rbx::instance rbx::instance::find_first_descendant(std::string name) {
	for (auto descendant : this->get_descendants())
		if (descendant.get_name() == name) return descendant;
	return instance();
}

rbx::instance rbx::instance::find_first_descendant_of_class(std::string name) {
	for (auto descendant : this->get_descendants())
		if (descendant.get_class_name() == name) return descendant;
	return instance();
}

std::vector<rbx::instance::attribute_entry> rbx::instance::get_attributes() {
    std::vector<rbx::instance::attribute_entry> result;
    if (!this->addr) return result;

    auto container = read<uintptr_t>(this->addr + Offsets::Instance::AttributeContainer);
    if (!container) return result;

    auto list = read<uintptr_t>(container + Offsets::Instance::AttributeList);
    if (!list) return result;

    // walk linked list, cap at 64 to avoid infinite loop
    int limit = 64;
    auto entry = list;
    while (entry && limit-- > 0) {
        rbx::instance::attribute_entry attr;

        // name is a string at entry + 0x8
        auto name_ptr = read<uintptr_t>(entry + 0x8);
        if (name_ptr) attr.name = read_string(name_ptr);
        if (attr.name.empty()) attr.name = "???";

        // type byte at entry + 0x10
        uint8_t type_byte = read<uint8_t>(entry + 0x10);

        // value at entry + AttributeToValue (0x18)
        uintptr_t val_addr = entry + Offsets::Instance::AttributeToValue;

        switch (type_byte) {
        case 1: { // bool
            attr.type = "bool";
            attr.value_str = read<bool>(val_addr) ? "true" : "false";
            break;
        }
        case 2: { // int
            attr.type = "int";
            attr.value_str = std::to_string(read<int>(val_addr));
            break;
        }
        case 3: // float / double
        case 4: {
            attr.type = "number";
            char buf[32];
            sprintf_s(buf, "%.4f", read<double>(val_addr));
            attr.value_str = buf;
            break;
        }
        case 5: { // string
            auto str_ptr = read<uintptr_t>(val_addr);
            attr.type = "string";
            attr.value_str = str_ptr ? read_string(str_ptr) : "";
            break;
        }
        case 6: { // Vector3
            attr.type = "Vector3";
            auto x = read<float>(val_addr);
            auto y = read<float>(val_addr + 4);
            auto z = read<float>(val_addr + 8);
            char buf[64];
            sprintf_s(buf, "%.3f, %.3f, %.3f", x, y, z);
            attr.value_str = buf;
            break;
        }
        case 7: { // Vector2
            attr.type = "Vector2";
            auto x = read<float>(val_addr);
            auto y = read<float>(val_addr + 4);
            char buf[48];
            sprintf_s(buf, "%.3f, %.3f", x, y);
            attr.value_str = buf;
            break;
        }
        default: {
            attr.type = std::format("type_{}", type_byte);
            char buf[32];
            sprintf_s(buf, "0x%llX", read<uintptr_t>(val_addr));
            attr.value_str = buf;
            break;
        }
        }

        if (!attr.name.empty() && attr.name != "???")
            result.push_back(attr);

        // next entry
        entry = read<uintptr_t>(entry + Offsets::Instance::AttributeToNext);
    }

    return result;
}