"""Test that each description XML is valid under the schema of GenApi 1.1.

The validator is the one of .NET, through PowerShell, so that the tests need no
other package. Where there is no PowerShell, the test says that it checked
nothing. In the CI, that is an error.
"""

import json
import os
import shutil
import subprocess
import sys
from pathlib import Path
from typing import Any
from xml.etree import ElementTree

from harvesters.core import Harvester

SCHEMA = (
    Path(__file__).resolve().parent.parent
    / "build"
    / "gentl"
    / "GenApiSchema_Version_1_1.xsd"
)
ROOT_TAG = "{http://www.genicam.org/GenApi/Version_1_1}RegisterDescription"
SHELLS = ("pwsh", "powershell", "powershell.exe")  # the last one is for WSL2

# Reads JSON with the schema and the documents, and writes one line for each
# document: "valid", or what is wrong with it.
SCRIPT = r"""
$ErrorActionPreference = 'Stop'
$in = [Console]::In.ReadToEnd() | ConvertFrom-Json
$settings = New-Object System.Xml.XmlReaderSettings
$settings.ValidationType = 'Schema'
$settings.ValidationFlags = $settings.ValidationFlags -bor
  [System.Xml.Schema.XmlSchemaValidationFlags]::ReportValidationWarnings
$text = New-Object System.IO.StringReader $in.schema
$schema = [System.Xml.XmlReader]::Create($text)
$null = $settings.Schemas.Add([NullString]::Value, $schema)
foreach ($document in $in.documents) {
  $text = New-Object System.IO.StringReader $document
  $result = 'valid'
  try {
    $reader = [System.Xml.XmlReader]::Create($text, $settings)
    while ($reader.Read()) {}
  } catch {
    $result = $_.Exception.GetBaseException().Message -replace '\s+', ' '
  }
  [Console]::Out.WriteLine($result)
}
"""


def validate(shell: str, documents: list[str]) -> list[str]:
    """Return "valid" or an error for each document."""
    data = {"schema": SCHEMA.read_text(encoding="utf-8-sig"), "documents": documents}
    output = subprocess.run(
        [shell, "-NoProfile", "-NonInteractive", "-Command", SCRIPT],
        input=json.dumps(data).encode("ascii"),
        check=True,
        stdout=subprocess.PIPE,
    ).stdout
    results = output.decode("utf-8", errors="replace").splitlines()
    assert len(results) == len(documents), results
    return results


def read_description(port: Any) -> str:
    """Read the XML where the port says it is: local:<name>;<address>;<length>."""
    _, address, length = port.url_info_list[0].url.split(";")
    _, data = port.read(int(address, 16), int(length, 16))
    return bytes(data).decode("utf-8")


def read_descriptions(producer: str) -> dict[str, str]:
    """Return the description XML of the camera and of each GenTL module."""
    with Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        with harvester.create() as acquirer:
            modules = {
                "system": acquirer.system,
                "interface": acquirer.interface,
                "device": acquirer.device,
                "camera": acquirer.remote_device,
                "stream": acquirer.data_streams[0],
            }
            return {name: read_description(m.port) for name, m in modules.items()}


def broken_copies(description: str) -> list[str]:
    """Return copies with one mistake each, to see that the validator works."""
    changes = (
        ("<pFeature>Width</pFeature>", "<pFeature>NoSuchFeature</pFeature>"),
        ("<Min>64</Min>", "<Min>small</Min>"),
        ("<Endianess>LittleEndian</Endianess>", ""),
    )
    copies = [description.replace(old, new, 1) for old, new in changes]
    assert description not in copies
    return copies


def main() -> None:
    shell = next(filter(None, map(shutil.which, SHELLS)), None)
    if shell is None:
        message = "The description XML was NOT checked: there is no PowerShell."
        if os.environ.get("CI"):
            sys.exit(message)
        print(message)
        return

    descriptions = read_descriptions(sys.argv[1])
    for name, description in descriptions.items():
        # The validator lets a document with an unknown namespace pass.
        assert ElementTree.fromstring(description).tag == ROOT_TAG, name

    broken = broken_copies(descriptions["camera"])
    results = validate(shell, [*descriptions.values(), *broken])
    for name, result in zip(descriptions, results):
        assert result == "valid", f"{name}: {result}"
    assert "valid" not in results[len(descriptions) :], results
    print(f"The schema accepts the description XML of: {', '.join(descriptions)}.")


if __name__ == "__main__":
    main()
