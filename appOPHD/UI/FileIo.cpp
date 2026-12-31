#include "FileIo.h"

#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"
#include "../ShellOpenPath.h"

#include "MessageBox.h"

#include <NAS2D/Utility.h>
#include <NAS2D/Filesystem.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/Math/Point.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <string>
#include <algorithm>
#include <cctype>
#include <compare>


FileIo::FileIo(FileLoadDelegate fileLoadHandler, FileSaveDelegate fileSaveHandler) :
	Window{"File I/O"},
	mFileLoadHandler{fileLoadHandler},
	mFileSaveHandler{fileSaveHandler},
	mMode{FileOperation::Load},
	mOpenSaveFolder{"Open Save Folder", {this, &FileIo::onOpenFolder}},
	mCancel{"Cancel", {this, &FileIo::onClose}},
	mFileOperation{"FileOp", {this, &FileIo::onFileIo}},
	mDeleteFile{"Delete", {this, &FileIo::onFileDelete}},
	mFileName{50, {this, &FileIo::onFileNameChange}},
	mListBox{{this, &FileIo::onFileSelect}}
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseDoubleClick().connect({this, &FileIo::onDoubleClick});
	eventHandler.keyDown().connect({this, &FileIo::onKeyDown});

	constexpr int margin = 12;
	constexpr int listWidth = 676;
	constexpr int listHeight = 256;
	constexpr int btnHeight = 26;
	constexpr int btnWidth = 86;

	mOpenSaveFolder.size({std::max(120, mOpenSaveFolder.size().x + constants::Margin), 22});
	add(mOpenSaveFolder, {margin + listWidth - mOpenSaveFolder.size().x, sWindowTitleBarHeight + 8});
#ifdef __EMSCRIPTEN__
	mOpenSaveFolder.visible(false);
#endif

	const int listY = sWindowTitleBarHeight + 36;
	mListBox.size({listWidth, listHeight});
	mListBox.visible(true);
	add(mListBox, {margin, listY});

	mFileName.size({listWidth, std::max(24, mFileName.size().y)});
	add(mFileName, {margin, mListBox.area().crossYPoint().y + 8});

	const int buttonRowY = mFileName.area().crossYPoint().y + 10;

	mFileOperation.size({btnWidth, btnHeight});
	mFileOperation.enabled(false);
	add(mFileOperation, {margin + listWidth - btnWidth, buttonRowY});

	mDeleteFile.size({btnWidth, btnHeight});
	mDeleteFile.enabled(false);
	add(mDeleteFile, {margin, buttonRowY});

	mCancel.size({btnWidth, btnHeight});
	add(mCancel, {mFileOperation.position().x - btnWidth - 8, buttonRowY});

	size({listWidth + margin * 2, buttonRowY + btnHeight + margin});
}


FileIo::~FileIo()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseDoubleClick().disconnect({this, &FileIo::onDoubleClick});
	eventHandler.keyDown().disconnect({this, &FileIo::onKeyDown});
}


void FileIo::showOpen(const std::string& directory)
{
	scanDirectory(directory);
	mGuidedSave = false;
	mMode = FileOperation::Load;
	title(constants::WindowFileIoTitleLoad);
	mFileOperation.text(constants::WindowFileIoLoad);
	show();
#ifdef __EMSCRIPTEN__
	mOpenSaveFolder.visible(false);
#endif
}


void FileIo::showSave(const std::string& directory, bool guided)
{
	scanDirectory(directory);
	mGuidedSave = guided;
	mSaveHighlight.clear();
	mMode = FileOperation::Save;
	title(constants::WindowFileIoTitleSave);
	mFileOperation.text(constants::WindowFileIoSave);
	show();
	if (guided) { mFileName.hasFocus(true); }
#ifdef __EMSCRIPTEN__
	mOpenSaveFolder.visible(false);
#endif
}


void FileIo::scanDirectory(const std::string& directory)
{
	mScanPath = (NAS2D::Utility<NAS2D::Filesystem>::get().prefPath() / NAS2D::VirtualPath{directory}).string();

	const auto& filesystem = NAS2D::Utility<NAS2D::Filesystem>::get();
	auto dirList = filesystem.directoryList(NAS2D::VirtualPath{directory});
	std::sort(dirList.begin(), dirList.end(), [](const auto& lhs, const auto& rhs) {
		const auto lhsStem = lhs.stem().string();
		const auto rhsStem = rhs.stem().string();
		const auto cmp = std::lexicographical_compare_three_way(
			lhsStem.begin(), lhsStem.end(),
			rhsStem.begin(), rhsStem.end(),
			[](unsigned char a, unsigned char b) {
				return std::tolower(a) <=> std::tolower(b);
			}
		);
		if (std::is_neq(cmp))
		{
			return std::is_lt(cmp);
		}
		return lhs.string() < rhs.string();
	});

	mListBox.clear();
	for (auto& dir : dirList)
	{
		if (!filesystem.isDirectory(NAS2D::VirtualPath{directory + dir.string()}))
		{
			mListBox.add(dir.stem().string());
		}
	}
}


void FileIo::onDoubleClick(NAS2D::MouseButton /*button*/, NAS2D::Point<int> position)
{
	if (!visible()) { return; } // ignore key presses when hidden.

	if (mListBox.area().contains(position))
	{
		if (mListBox.isItemSelected() && !mFileName.isEmpty())
		{
			onFileIo();
		}
	}
}


/**
 * Event handler for Key Down.
 */
void FileIo::onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier /*mod*/, bool /*repeat*/)
{
	if (!visible()) { return; } // ignore key presses when hidden.

	if (key == NAS2D::KeyCode::Enter || key == NAS2D::KeyCode::KeypadEnter)
	{
		if (!mFileName.isEmpty())
		{
			onFileIo();
		}
	}
	else if (key == NAS2D::KeyCode::Escape)
	{
		onClose();
	}
}


void FileIo::onOpenFolder() const
{
	shellOpenPath(mScanPath);
}


void FileIo::onFileSelect()
{
	mFileName.text(mListBox.isItemSelected() ? mListBox.selected().text : "");
}


void FileIo::onFileNameChange(TextField& control)
{
	std::string sFile = control.text();

	const std::string RestrictedFilenameChars = "\\/:*?\"<>|";

	if (sFile.empty()) // no blank filename
	{
		mFileOperation.enabled(false);
		mDeleteFile.enabled(false);
	}
	else if (sFile.find_first_of(RestrictedFilenameChars) != std::string::npos)
	{
		mFileOperation.enabled(false);
		mDeleteFile.enabled(false);
	}
	else
	{
		mFileOperation.enabled(true);
		mDeleteFile.enabled(true);
	}
}


void FileIo::onClose()
{
	visible(false);
	mFileName.clear();
}


void FileIo::onFileIo()
{
	if(mMode == FileOperation::Save)
	{
		if(mFileSaveHandler) { mFileSaveHandler(mFileName.text()); }
	}

	if(mMode == FileOperation::Load)
	{
		mFileLoadHandler(mFileName.text());
	}
	mFileName.clear();
	mFileOperation.enabled(false);
}


void FileIo::onFileDelete()
{
	std::string filename = constants::SaveGamePath + mFileName.text() + ".xml";

	try
	{
		if(doYesNoMessage(constants::WindowFileIoTitleDelete, "Are you sure you want to delete " + mFileName.text() + "?"))
		{
			NAS2D::Utility<NAS2D::Filesystem>::get().del(NAS2D::VirtualPath{filename});
		}
	}
	catch(const std::exception& e)
	{
		doNonFatalErrorMessage("Delete Failed", e.what());
	}

	mFileName.clear();
	mDeleteFile.enabled(false);
	scanDirectory(constants::SaveGamePath);
}


void FileIo::drawClientArea(NAS2D::Renderer& renderer) const
{
	const auto& font = Control::getDefaultFont();
#ifdef __EMSCRIPTEN__
	const std::string storageNote = "Browser Storage";
	renderer.drawText(
		font,
		storageNote,
		NAS2D::Point<int>{area().endPoint().x - font.width(storageNote) - 12, position().y + sWindowTitleBarHeight + 12},
		NAS2D::Color{120, 136, 158}
	);
#endif

	if (mGuidedSave)
	{
		const auto prompt = mFileName.isEmpty() ? "Type a name for your colony below the list." : "Click Save. To return later, choose Continue on the main menu.";
		renderer.drawText(font, prompt, position() + NAS2D::Vector{12, sWindowTitleBarHeight + 12}, TutorialHighlight::Gold);
		const auto& target = mFileOperation.enabled() ? mFileOperation.area() : mFileName.area();
		mSaveHighlight.drawBox(renderer, target.inset(-2));
	}

	if (mListBox.isEmpty())
	{
		renderer.drawText(
			font,
			"No saved colonies found.",
			NAS2D::Point<int>{mListBox.position().x + 14, mListBox.position().y + 14},
			NAS2D::Color{120, 136, 158}
		);
	}
}
