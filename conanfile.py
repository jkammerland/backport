from conan import ConanFile
from conan.tools.cmake import CMake, CMakeToolchain, CMakeDeps, cmake_layout


class BackportConan(ConanFile):
    name = "backport"
    version = "1.0.7"
    license = "MIT"
    url = "https://github.com/jkammerland/backport"
    description = "Header-only backports of selected C++23/26 facilities (expected, move_only_function)."
    topics = ("c++23", "expected", "move-only-function", "header-only")
    settings = "os", "arch", "compiler", "build_type"
    package_type = "header-library"
    no_copy_source = True
    exports_sources = ("CMakeLists.txt", "cmake/*", "include/*", "LICENSE", "README.md", "tests/*", "vcpkg-overlay/*")

    options = {
        "with_system_expected": [True, False],
    }
    default_options = {
        "with_system_expected": True,
    }

    requires = ("tl-expected/1.1.0",)

    def layout(self):
        cmake_layout(self, src_folder=".")

    def generate(self):
        tc = CMakeToolchain(self)
        tc.cache_variables["backport_USE_SYSTEM_EXPECTED"] = "ON" if self.options.with_system_expected else "OFF"
        tc.cache_variables["backport_ALLOW_EXPECTED_DOWNLOAD"] = "OFF"
        tc.cache_variables["backport_BUILD_TESTS"] = "OFF"
        tc.cache_variables["backport_INSTALL"] = "ON"
        tc.generate()

        deps = CMakeDeps(self)
        deps.generate()

    def build(self):
        cm = CMake(self)
        cm.configure()
        cm.build()

    def package(self):
        cm = CMake(self)
        cm.install()

    def package_info(self):
        self.cpp_info.set_property("cmake_file_name", "backport")
        self.cpp_info.set_property("cmake_target_name", "backport::backport")
        self.cpp_info.includedirs = ["include"]
