import { useEffect, useState } from "react";
import { useNavigate } from "react-router-dom";
import { getReports, deleteReport, downloadReport } from "../services/deviceService";
import { Button } from "../components/ui";
import LoadingIcon from "../components/LoadingIcon";
import toast from "react-hot-toast";
import ConfirmationModal from "../components/ConfirmationModal";
import DownloadModal from "../components/DownloadModal";
import { MdDelete, MdFileDownload } from "react-icons/md";

const Report = () => {
  const [reportData, setReportData] = useState([]);
  const [showConfirmation, setShowConfirmation] = useState(false);
  const [isLoading, setIsLoading] = useState(false);
  const [error, setError] = useState("");
  const [path, setPath] = useState("");
  const navigate = useNavigate();
  const [showDownloadModal, setShowDownloadModal] = useState(false);
  const [selectedFileInfo, setSelectedFileInfo] = useState(null);

  const [selectedFolder, setSelectedFolder] = useState(() => {
    const savedFolder = sessionStorage.getItem("report_selected_folder");
    return savedFolder ? JSON.parse(savedFolder) : {
      path: "DCN_FOLDER",
      pathType: "DCN_FOLDER",
    };
  });

  const fetchReportData = async (folder = selectedFolder) => {
    try {
      setIsLoading(true);
      const data = await getReports(folder.path, folder.pathType);

      const folderData = [];
      const folderCount = data.SD_CARD_FOLDER_RECORD?.FOLDER_COUNT || 0;

      for (let i = 1; i <= folderCount; i++) {
        const folderItem = data.SD_CARD_FOLDER_RECORD[`FOLDER_DATA_${i}`];
        if (folderItem) {
          const item = {
            name: folderItem[0],
            path: folderItem[1],
            type: folderItem[2],
            createdDate: folderItem[3],
            modifiedDate: folderItem[4],
            content: folderItem[5],
            brand: folderItem[6] !== "N/A" ? folderItem[6] : null,
            model: folderItem[7] !== "N/A" ? folderItem[7] : null,
            totalLogs: folderItem[8] !== undefined ? folderItem[8] : null,
            size: folderItem[9] !== undefined ? folderItem[9] : null,
            fileType: folderItem[10],
          };
          folderData.push(item);
        }
      }

      setReportData(folderData);
    } catch (error) {
      setError(error || "FAILED TO LOAD REPORT DATA");
    } finally {
      setIsLoading(false);
    }
  };

  useEffect(() => {
    fetchReportData();
    sessionStorage.setItem("report_selected_folder", JSON.stringify(selectedFolder));
  }, [selectedFolder]);

  const showBrand = reportData.some((item) => item.brand && item.brand !== "N/A");
  const showModel = reportData.some((item) => item.model && item.model !== "N/A");
  const showTotalLogs = reportData.some(
    (item) => item.totalLogs && item.totalLogs !== "N/A"
  );
  const showSize = reportData.some((item) => item.size && item.size !== "N/A");
  const showContent = reportData.some(
    (item) => item.content && item.content !== "N/A"
  );

  const handleFolderClick = (folder, fileType) => {
    if (folder.fileType === "FOLDER") {
      setSelectedFolder({
        path: folder.path,
        pathType: folder.type,
      });
    }
    if (fileType === "FILE") {
      const totalLogs = folder.totalLogs ?? 0;

      navigate("/ReportView", {
        state: {
          path: folder.path,
          total_Logs: totalLogs,
        },
      });
    }
  };

  const handleDelete = async (deletePath) => {
    try {
      const message = await deleteReport(deletePath);
      toast.success(message || "DELETED SUCCESSFULLY", { duration: 1500 });
      setReportData((prevData) =>
        prevData.filter((item) => item.path !== deletePath)
      );
    } catch (error) {
      toast.error(error || "FAILED DELETING FOLDER");
    } finally {
      setShowConfirmation(false);
    }
  };


  const handleDownload = async (path, fileName) => {
    try {
      const blob = await downloadReport(path, fileName);
      const url = window.URL.createObjectURL(new Blob([blob]));
      const link = document.createElement('a');
      link.href = url;
      link.download = fileName.endsWith('.csv') ? fileName : `${fileName}.csv`;
      document.body.appendChild(link);
      link.click();
      link.remove();
      window.URL.revokeObjectURL(url);
    } catch (error) {
      alert(error || 'Could not download the file.');
    }
  };


  const handleBack = () => {
    if (selectedFolder.path === "DCN_FOLDER") return;

    const pathParts = selectedFolder.path.split("/");
    pathParts.pop();
    const parentPath = pathParts.join("/") || "DCN_FOLDER";

    const newPathType =
      selectedFolder.pathType === "SUB_FOLDER" ? "DCN_FOLDER" : "SUB_FOLDER";

    setSelectedFolder({
      path: parentPath,
      pathType: newPathType,
    });
  };

  if (error) {
    return (
      <div className="flex justify-center text-red-500 font-bold">{error}</div>
    );
  }

  return (
    <>
      {showConfirmation && (
        <ConfirmationModal
          message={"Are You Sure You want to Delete ?"}
          onConfirm={() => handleDelete(path)}
          onCancel={() => setShowConfirmation(false)}
        />
      )}
      <div className="p-6 h-full text-gray-800 bg-gray-50 flex flex-col gap-6">
        {/* Display Current Directory Path */}
        <div className="bg-white border border-gray-200 p-4 rounded-xl shadow-sm flex justify-between items-center">
          <h2 className="text-sm font-bold text-gray-600 tracking-widest uppercase flex items-center gap-2">
            <span className="text-orange-500">CURRENT DIRECTORY:</span> {selectedFolder.path}
          </h2>
          {selectedFolder.pathType !== "DCN_FOLDER" && (
            <Button
              label="BACK"
              variant="secondary"
              onClick={handleBack}
              disabled={isLoading}
              className="!px-6 uppercase tracking-widest text-[10px] shadow-sm"
            />
          )}
        </div>
        <div>
          {isLoading ? (
            <div className="flex justify-center items-center">
              <LoadingIcon />
            </div>
          ) : (
            <div className="overflow-x-auto relative custom-scrollbar rounded-xl border border-gray-200 shadow-sm">
              <table className="min-w-full bg-white">
                <thead className="bg-gray-50 border-b border-gray-200">
                  <tr>
                    <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">SR No</th>
                    <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">NAME</th>
                    <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">
                      DATE OF CREATION
                    </th>
                    <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">
                      DATE OF MODIFICATION
                    </th>
                    {showContent && (
                      <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">CONTENT</th>
                    )}
                    {showBrand && (
                      <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">MAKE</th>
                    )}
                    {showModel && (
                      <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">MODEL</th>
                    )}
                    {showTotalLogs && (
                      <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">TOTAL LOGS</th>
                    )}
                    {showSize && (
                      <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">SIZE (kb)</th>
                    )}
                    {
                      reportData.find((item) => item.fileType === "FILE") ?
                        <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">ACTION</th> :
                        <th className="text-left px-4 py-3 text-[10px] uppercase tracking-widest text-gray-600 font-bold whitespace-nowrap">DELETE</th>
                    }
                  </tr>
                </thead>
                <tbody className="divide-y divide-gray-100">
                {reportData.map((item, index) => (
                  <tr key={index} className="hover:bg-gray-50 transition-colors group">
                    <td className="px-4 py-3 text-xs text-gray-600 font-mono">{index + 1}</td>
                    <td
                      onClick={() => handleFolderClick(item, item.fileType)}
                      className={`px-4 py-3 ${item.fileType === "FOLDER" ? "cursor-pointer hover:bg-gray-100/80 rounded " : ""}`}
                    >
                      <div className="flex items-center space-x-3">
                        <img
                          className="h-5 w-5 opacity-90 group-hover:opacity-100 transition-opacity drop-shadow-sm"
                          src={
                            item.fileType === "FOLDER"
                              ? "folder.png"
                              : "fileIcon.png"
                          }
                          alt="icon"
                        />
                        <span className="font-semibold text-gray-800 text-[12px] tracking-wide">{item.name}</span>
                      </div>
                    </td>
                    <td className="px-4 py-3 text-gray-600 text-[12px]">{item.createdDate}</td>
                    <td className="px-4 py-3 text-gray-600 text-[12px]">{item.modifiedDate}</td>
                    {showContent && (
                      <td className="px-4 py-3 text-gray-600 text-[12px]">{item.content}</td>
                    )}
                    {showBrand && (
                      <td className="px-4 py-3 text-gray-600 text-[12px]">{item.brand || "-"}</td>
                    )}
                    {showModel && (
                      <td className="px-4 py-3 text-gray-600 text-[12px]">{item.model || "-"}</td>
                    )}
                    {showTotalLogs && (
                      <td className="px-4 py-3 text-xs text-orange-500 font-mono font-semibold">
                        {item.totalLogs ?? "N/A"}
                      </td>
                    )}
                    {showSize && (
                      <td className="px-4 py-3 text-gray-600 text-[12px]">{item.size || "-"}</td>
                    )}
                    <td className="px-4 py-3 flex gap-2">
                      <Button
                        label={<MdDelete size={18} />}
                        disabled={
                          item.fileType === "FILE" &&
                          item.name === "DEVICE_RECORDS.csv"
                        }
                        variant="danger"
                        className="!p-2 shadow-sm"
                        onClick={() => {
                          setPath(item.path);
                          setShowConfirmation(true);
                        }}
                      />
                      {
                        item.fileType === "FILE" && (
                          <>
                            <Button 
                              label={<MdFileDownload size={18} />}
                              variant="secondary"
                              className="!p-2 !text-orange-500 border-orange-100 hover:bg-orange-50 hover:border-orange-200 shadow-sm"
                              onClick={() => {
                                setSelectedFileInfo({
                                  filePath: item.path,
                                  fileName: item.name,
                                  fileDate: item.createdDate,
                                });
                                setShowDownloadModal(true);
                              }}
                            />
                          </>
                        )
                      }
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
            </div>
          )}
        </div>
      </div>
      {showDownloadModal && selectedFileInfo && (
        <DownloadModal
          isOpen={showDownloadModal}
          onClose={() => setShowDownloadModal(false)}
          filePath={selectedFileInfo.filePath}
          fileName={selectedFileInfo.fileName}
          fileDate={selectedFileInfo.fileDate}
        />
      )}
    </>
  );
};

export default Report;