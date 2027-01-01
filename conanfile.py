from conan import ConanFile
from conan.tools.files import copy
from conan.tools.layout import basic_layout


class NotreConan(ConanFile):
    name = "notre"
    version = "4.2.0"
    license = "Apache-2.0 WITH LLVM-exception"
    url = "https://github.com/alexios-angel/notre"
    homepage = "https://github.com/alexios-angel/notre"
    # Who wrote CTRE, from which notre was made. Problems with notre go to its url.
    author = "Hana Dusíková (ctre@hanicka.net)"
    description = "Regular expressions that the compiler reads, checks and turns into code"
    topics = ("regex", "constexpr", "compile-time", "header-only")
    package_type = "header-library"
    exports_sources = "include/*", "compat/*", "LICENSE", "NOTICE"
    no_copy_source = True

    def layout(self):
        basic_layout(self)

    def package(self):
        for name in ("LICENSE", "NOTICE"):
            copy(self, name, self.source_folder, f"{self.package_folder}/licenses")
        copy(self, "*.hpp", f"{self.source_folder}/include", f"{self.package_folder}/include")
        copy(self, "*", f"{self.source_folder}/compat", f"{self.package_folder}/compat")

    def package_id(self):
        self.info.clear()

    def package_info(self):
        self.cpp_info.bindirs = []
        self.cpp_info.libdirs = []
        self.cpp_info.set_property("cmake_target_name", "notre::notre")
