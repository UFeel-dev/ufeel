#ifndef LIBRARY_TESTSUPPORT_MODELFOLDER_HPP
#define LIBRARY_TESTSUPPORT_MODELFOLDER_HPP

#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>

class ModelFolder
{
public:

    explicit ModelFolder(
        const std::filesystem::path& models
    )
        : path_(
              std::filesystem::temp_directory_path() /
              ("ufeel-models-" +
               std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))
          )
    {
        std::filesystem::copy(models, path_, std::filesystem::copy_options::recursive);
    }

    ModelFolder(const ModelFolder&) = delete;
    ModelFolder(ModelFolder&&) = delete;
    auto operator=(const ModelFolder&) -> ModelFolder& = delete;
    auto operator=(ModelFolder&&) -> ModelFolder& = delete;

    ~ModelFolder()
    {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    void replace(
        const std::string& model, const std::string& other
    ) const
    {
        std::filesystem::copy_file(
            path_ / other, path_ / model, std::filesystem::copy_options::overwrite_existing
        );
    }

    void cutInHalf(
        const std::string& model
    ) const
    {
        auto const file = path_ / model;
        std::filesystem::resize_file(file, std::filesystem::file_size(file) / 2);
    }

    [[nodiscard]] auto path() const -> std::string
    {
        return path_.string();
    }

private:

    std::filesystem::path path_;
};

#endif // LIBRARY_TESTSUPPORT_MODELFOLDER_HPP
