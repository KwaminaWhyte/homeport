/* The subset of MFC: text, rectangles, files and exceptions. */
#include <afxwin.h>
#include <stdio.h>
#include <string.h>

extern "C" const char kit_program_name[] = "mfc_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

int main(void)
{
    CString text("Murk"), more;
    more.Format("%s has %d levels, %5.1f", (LPCTSTR)text, 40, 2.5);
    CHECK(more == "Murk has 40 levels,   2.5" && more.GetLength() == 25);
    CHECK((text + "!").Right(2) == "k!" && more.Left(4) == text && more.Mid(5, 3) == "has" && more.Find("levels") == 12);
    text.MakeUpper();
    CHECK(text == "MURK" && text.CompareNoCase("murk") == 0 && !text.IsEmpty());
    char plain[32];
    sprintf(plain, "%s", text); /* old programs pass the object itself */
    CHECK(!strcmp(plain, "MURK"));

    CRect rect(10, 20, 40, 60);
    CHECK(rect.Width() == 30 && rect.Height() == 40 && rect.PtInRect(CPoint(10, 59)) && !rect.PtInRect(CPoint(40, 20)));

    const char *path = "mfc_test.tmp";
    {
        CFile file(path, CFile::modeCreate | CFile::modeWrite);
        file.Write("0123456789", 10);
        file.Close();
    }
    CFile file;
    CHECK(file.Open(path, CFile::modeRead) && file.GetLength() == 10);
    CHECK(file.Seek(4, CFile::begin) == 4 && file.Read(plain, sizeof plain) == 6 && !memcmp(plain, "456789", 6));
    file.Close();
    remove(path);
    CHECK(!file.Open("no such file", CFile::modeRead));

    bool caught = false;
    TRY { CFile missing("no such file", CFile::modeRead); }
    CATCH(CFileException, error) { caught = true; }
    END_CATCH
    CHECK(caught);
    return 0;
}
