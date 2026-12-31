import { useState } from 'react';
import { BASE_URL } from '../config';
import toast from 'react-hot-toast';
import { X, LoaderIcon } from 'lucide-react';

const DownloadModal = ({
  isOpen,
  onClose,
  filePath,
  fileName,
  fileDate
}) => {
  const [editableFileName, setEditableFileName] = useState(
    fileName ? fileName.replace(/\.[^/.]+$/, "") : ""
  );
  const [isEditingFileName, setIsEditingFileName] = useState(false);
  const [selectedFormat, setSelectedFormat] = useState("PDF");
  const [isDownloading, setIsDownloading] = useState(false);
  const [isViewing, setIsViewing] = useState(false);

  // Don't render if modal is not open
  if (!isOpen) return null;

  const handleFileNameEdit = () => {
    setIsEditingFileName(true);
  };

  const handleFileNameSave = () => {
    if (editableFileName.trim()) {
      setIsEditingFileName(false);
    }
  };

  const handleFileNameCancel = () => {
    // Reset to original name without extension
    const nameWithoutExtension = fileName.replace(/\.[^/.]+$/, "");
    setEditableFileName(nameWithoutExtension);
    setIsEditingFileName(false);
  };

  const handleDownload = async () => {
    try {
      console.log("function called");
      setIsDownloading(true);
      const baseFileName = editableFileName.trim() ||
        fileName.replace(/\.[^/.]+$/, "") ||
        `batch_${new Date().toISOString().slice(0, 10).replace(/-/g, '_')}_${Date.now()}`;

      const finalFileName = `${baseFileName}_${fileDate}`;

      let fileFormat;


      if (selectedFormat === "PDF") {
        fileFormat = "pdf";
      } else if (selectedFormat === "CSV") {
        fileFormat = "csv";
      } else if (selectedFormat === "XLS") {
        fileFormat = "xls";
      } else if (selectedFormat === "AUDIO(WAV)") {
        fileFormat = "audio(wav)"
      } else if (selectedFormat === "AUDIO(MP3)") {
        fileFormat = "audio(mp3)"
      }

      const fileType = "download";
      const downloadUrl = `${BASE_URL}/REPORT_LOG_DOWNLOAD?FILE_PATH=${encodeURIComponent(filePath)}&FILE_FORMAT=${fileFormat}&FILE_NAME=${encodeURIComponent(finalFileName)}&FILE_TYPE=${fileType}`;

      try {
        const response = await fetch(downloadUrl);
        console.log("Response status:", response.status);
        if (!response.ok) {
          throw new Error(`HTTP error! status: ${response.status}`);
        }

        const blob = await response.blob();
        const url = window.URL.createObjectURL(blob);
        const link = document.createElement('a');
        link.href = url;
        // link.download = `${finalFileName}.${fileFormat}`;
        link.download = `${finalFileName}`;

        document.body.appendChild(link);
        link.click();
        document.body.removeChild(link);
        window.URL.revokeObjectURL(url);

        toast.success(`${selectedFormat} download started successfully!`, {
          duration: 2000,
        });
      } catch (fetchError) {
        console.warn("Fetch method failed, trying direct link method:", fetchError);
        const link = document.createElement('a');
        link.href = downloadUrl;
        link.download = `${finalFileName}.${fileFormat}`;

        toast.success(`${selectedFormat} download initiated!`, {
          duration: 2000,
        });
      }
    } catch (error) {
      console.error("Download error:", error);
      toast.error("Failed to download file. Please check your connection and try again.");
    } finally {
      setIsDownloading(false);
      onClose();
    }
  };

  const handleView = async () => {
    try {
      setIsViewing(true);
      const baseFileName = editableFileName.trim() ||
        fileName.replace(/\.[^/.]+$/, "") ||
        `batch_${new Date().toISOString().slice(0, 10).replace(/-/g, '_')}_${Date.now()}`;

      const finalFileName = `${baseFileName}_${fileDate}`;

      let fileFormat;
      if (selectedFormat === "PDF") {
        fileFormat = "pdf";
      } else if (selectedFormat === "CSV") {
        fileFormat = "csv";
      } else if (selectedFormat === "XLS") {
        fileFormat = "xls";
      } else if (selectedFormat === "AUDIO(WAV)") {
        fileFormat = "audio(wav)"
      } else if (selectedFormat === "AUDIO(MP3)") {
        fileFormat = "audio(mp3)"
      }

      const fileType = "view";
      const viewUrl = `${BASE_URL}/REPORT_LOG_DOWNLOAD?FILE_PATH=${filePath}&FILE_FORMAT=${fileFormat}&FILE_NAME=${finalFileName}&FILE_TYPE=${fileType}`;
      console.log("View URL:", viewUrl);
      const newWindow = window.open(viewUrl, '_blank', 'noopener,noreferrer');

      if (newWindow) {
        toast.success(`${selectedFormat} opened for viewing!`, {
          duration: 2000,
        });
      }
    } catch (error) {
      console.error("View error:", error);
      toast.error("Failed to view file. Please check your connection and try again.");
    } finally {
      setIsViewing(false);
      onClose();
    }
  };

  return (
    <div className="fixed inset-0 flex items-center justify-center bg-gray-900 bg-opacity-50 p-4 z-50 w-full">
      <div className="bg-white rounded-lg shadow-xl w-1/2 h-auto">
        <div className="flex justify-end p-6 border-b border-gray-200">
          <button
            onClick={onClose}
            className="text-gray-500 hover:text-gray-700 transition"
          >
            <X size={24} />
          </button>
        </div>

        <div className="p-6">
          <div className="mb-6">
            <h3 className="xl:text-sm 2xl:text-lg font-semibold text-gray-800 mb-3">FILE NAME</h3>
            <div className="flex items-center space-x-2 mb-4">
              <span className="text-sm text-gray-600 font-medium">Name:</span>
              {isEditingFileName ? (
                <div className="flex items-center space-x-2 flex-1">
                  <input
                    type="text"
                    value={editableFileName}
                    onChange={(e) => setEditableFileName(e.target.value)}
                    className="flex-1 px-2 py-1 border border-gray-300 rounded focus:outline-none focus:ring-2 focus:ring-blue-500"
                    placeholder="Enter file name"
                  />
                  <button
                    className='bg-gray-800 text-white px-6 py-2 rounded-md hover:bg-gray-900 transition font-semibold text-sm'
                    type='submit'
                    onClick={handleFileNameSave}
                  >
                    SAVE
                  </button>
                  <button
                    type='submit'
                    className='bg-gray-800 text-white px-6 py-2 rounded-md hover:bg-gray-900 transition font-semibold text-sm'
                    onClick={handleFileNameCancel}
                  >
                    CANCEL
                  </button>
                </div>
              ) : (
                <div className="flex items-center space-x-2 flex-1">
                  <span className="text-sm text-gray-800 flex-1">{editableFileName}</span>
                  <button
                    className='bg-gray-800 text-white px-6 py-2 rounded-md hover:bg-gray-900 transition font-semibold text-sm'
                    onClick={handleFileNameEdit}
                    type='submit'
                  >
                    <span className='text-sm'>
                      <svg xmlns="http://www.w3.org/2000/svg"
                        width="24" height="16" viewBox="0 0 24 24"
                        fill="none" stroke="currentColor" stroke-width="2"
                        stroke-linecap="round" stroke-linejoin="round"
                        class="lucide lucide-pencil-icon lucide-pencil">
                        <path d="M21.174 6.812a1 1 0 0 0-3.986-3.987L3.842 16.174a2 2 0 0 0-.5.83l-1.321 4.352a.5.5 0 0 0 .623.622l4.353-1.32a2 2 0 0 0 .83-.497z" />
                        <path d="m15 5 4 4" />
                      </svg>
                    </span>
                  </button>
                </div>
              )}
            </div>
            {/* Date Display (Non-editable) */}
            <div className="flex items-center space-x-2 mb-4">
              <span className="text-sm text-gray-600 font-medium">Date:</span>
              <span className="text-sm text-gray-800">{fileDate}</span>
            </div>
          </div>

          {/* Format Selection Section */}
          <div className="mb-6">
            <h3 className="xl:text-sm 2xl:text-lg font-semibold text-gray-800 mb-3">CHOOSE FORMAT</h3>
            <p className="text-sm text-gray-600 mb-4">
              Select the format you want to download the file in:
            </p>
            <select
              value={selectedFormat}
              onChange={(e) => setSelectedFormat(e.target.value)}
              className="w-full px-3 py-2 border border-gray-300 rounded-md focus:outline-none focus:ring-2 focus:ring-blue-500"
            >
              <option value="PDF">PDF</option>
              <option value="AUDIO(WAV)">AUDIO (wav)</option>
              <option value="AUDIO(MP3)">AUDIO (mp3)</option>
              <option value="CSV">CSV</option>
              <option value="XLS">XLS</option>
            </select>
          </div>
        </div>

        <div className="flex flex-row justify-end p-6 gap-4 border-t border-gray-200">
          <button
            className='bg-gray-800 text-white px-6 py-2 rounded-md hover:bg-gray-900 transition font-semibold text-sm'
            type='submit'
            onClick={handleView}
          >
            VIEW
          </button>
          <button
            type='submit'
            disabled={isDownloading}
            onClick={handleDownload}
            className='bg-gray-800 text-white px-6 py-2 rounded-md hover:bg-gray-900 transition font-semibold text-sm'
          >
            {isDownloading ? <LoaderIcon /> : "DOWNLOAD"}
          </button>
        </div>
      </div>
    </div>
  );
};

export default DownloadModal;