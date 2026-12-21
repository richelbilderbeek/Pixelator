// Tests all classes and dialogs, used to measure the code coverage
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QImage>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSlider>
#include <QTimer>

#include "qtpixelatormaindialog.h"
#include "qtpixelatormenudialog.h"
#include "pixelatormaindialog.h"
#include "pixelatormenudialog.h"

namespace {

int n_errors = 0;

void check(const bool condition, const std::string& description)
{
  if (!condition)
  {
    std::cerr << "Test failed: " << description << '\n';
    ++n_errors;
  }
}

const std::string source_filename = "pixelator_test_source.png";
const std::string not_an_image_filename = "pixelator_test_not_an_image.txt";
const std::string result_filename = "pixelator_test_result.png";

/// An image of 3x2 pixels, with a black and a white column
QImage create_source()
{
  QImage image(3, 2, QImage::Format_RGB32);
  image.fill(qRgb(0, 0, 0));
  image.setPixel(1, 0, qRgb(200, 200, 200));
  image.setPixel(1, 1, qRgb(200, 200, 200));
  return image;
}

void test_main_dialog()
{
  const QPixmap source = QPixmap::fromImage(create_source());
  const QImage same = ribi::PixelatorMainDialog::DoPixelate(source, 1).toImage();
  check(same == create_source().convertToFormat(same.format()), "Pixelating with a pixel size of one changes nothing");
  // Pixels of 2x2: the first pixel averages a black and white column, the last column stays black
  const QImage result = ribi::PixelatorMainDialog::DoPixelate(source, 2).toImage();
  check(result.pixel(0, 0) == qRgb(100, 100, 100), "Average the colors of a pixel");
  check(result.pixel(1, 1) == qRgb(100, 100, 100), "A pixel has one color");
  check(result.pixel(2, 0) == qRgb(0, 0, 0), "The last column is a pixel of its own");
}

void test_menu_dialog()
{
  ribi::PixelatorMenuDialog d;
  for (const std::string arg: {"--about", "--help", "--history", "--licence", "--version"})
  {
    check(d.Execute( {"Pixelator", arg} ) == 0, "Command-line argument " + arg);
  }
  check(d.Execute( {"Pixelator"} ) == 0, "Without arguments, show the help");
  check(d.Execute( {"Pixelator", "-x"} ) == 1, "Unknown argument");
}

/// The filenames to select in the next file dialogs.
/// An empty filename cancels the file dialog
std::deque<std::string> filenames_to_select;

/// Handle every modal dialog regularly, so that a modal dialog does not block the test:
/// a file dialog selects the next filename, any other dialog is closed
void handle_modal_dialogs_regularly()
{
  QTimer * const timer = new QTimer(qApp);
  QObject::connect(timer, &QTimer::timeout, []()
    {
      QWidget * const w = QApplication::activeModalWidget();
      if (!w) return;
      QFileDialog * const file_dialog = qobject_cast<QFileDialog*>(w);
      if (file_dialog && !filenames_to_select.empty() && !filenames_to_select.front().empty())
      {
        // Type the filename, as a file dialog may not have read its folder yet
        file_dialog->findChild<QLineEdit*>("fileNameEdit")->setText(
          QDir::current().absoluteFilePath(filenames_to_select.front().c_str())
        );
        filenames_to_select.pop_front();
        static_cast<QDialog*>(file_dialog)->accept();
        return;
      }
      if (file_dialog && !filenames_to_select.empty()) filenames_to_select.pop_front();
      w->close();
    }
  );
  timer->start(100);
}

void test_qt_main_dialog()
{
  create_source().save(source_filename.c_str());
  {
    std::ofstream f(not_an_image_filename);
    f << "Not an image\n";
  }
  ribi::QtPixelatorMainDialog d;
  d.show();
  QSlider * const box = d.findChild<QSlider*>("pixels");
  // Changing the threshold or saving before loading an image does nothing
  box->setValue(box->value() + 1);
  filenames_to_select = { result_filename };
  d.findChild<QPushButton*>("button_save")->click();
  check(!QFile::exists(result_filename.c_str()), "Nothing is saved before loading an image");
  // Cancel loading, load something that is not an image, then load an image twice
  filenames_to_select = { "", not_an_image_filename, source_filename, source_filename };
  for (int i = 0; i != 4; ++i) d.findChild<QPushButton*>("button_load")->click();
  box->setValue(box->value() + 1);
  // Cancel saving, then save
  filenames_to_select = { "", result_filename };
  d.findChild<QPushButton*>("button_save")->click();
  d.findChild<QPushButton*>("button_save")->click();
  check(QFile::exists(result_filename.c_str()), "The result is saved");
  check(filenames_to_select.empty(), "All file dialogs are shown");
}

void test_qt_menu_dialog()
{
  ribi::QtPixelatorMenuDialog d;
  d.show();
  d.findChild<QPushButton*>("button_about")->click();
  d.findChild<QPushButton*>("button_start")->click();
  check(d.isVisible(), "The menu is visible");
  d.findChild<QPushButton*>("button_quit")->click();
  check(!d.isVisible(), "Quit closes the menu");
}

} //~namespace

int main(int argc, char * argv[])
{
  test_menu_dialog();

  QApplication app(argc, argv);
  handle_modal_dialogs_regularly();
  test_main_dialog();
  test_qt_main_dialog();
  test_qt_menu_dialog();

  for (const std::string& filename: {source_filename, not_an_image_filename, result_filename})
  {
    std::remove(filename.c_str());
  }

  if (n_errors != 0)
  {
    std::cerr << n_errors << " test(s) failed\n";
    return EXIT_FAILURE;
  }
  std::cout << "All tests passed\n";
  return EXIT_SUCCESS;
}
